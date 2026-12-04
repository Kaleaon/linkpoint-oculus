// diagnostics.h — automated bug / log reporting for linkpoint-oculus.
//
// M1: the family spec (bug-reporting-spec.md, Android goal hidden_files,
// Joe's order Dec 1, 2026) requires every Linkpoint shell to capture
// crashes, errors and logs and send them to Tinker immediately — no
// more silent crashes (the Nov 28 PC login crash left no evidence).
//
// This is the C++ translation of the shared core package
// (app.linkpoint.core.diagnostics: LogBuffer / LpLog / BugReport /
// ReportRedactor / DiagnosticsReporter) for a shell the Kotlin core
// cannot reach. Same schema (v1), same redaction rules, same
// endpoint, same queue semantics — translation, never a second
// design. The base half (a C ABI diagnostics surface in
// linkpoint-base) is a follow-up for the base route; this module
// captures in the shell and POSTs straight to the public ingest.
//
// Design (the split that makes crash reporting work):
//   * LpLog writes every line to an in-memory ring buffer AND mirrors
//     it to linkpoint-oculus.log, so a crash still leaves a tail.
//   * Crash handlers (vectored handler on Windows, signals +
//     set_terminate elsewhere) write ONLY a small marker file —
//     async-signal-safe, no allocation on a dying thread. The next
//     launch turns the marker + the log-file tail into a CRASH
//     report. A handler that allocates on a crashing thread is
//     exactly the deadlock the spec warns about, so none does.
//   * DiagnosticsReporter::capture is synchronous and never blocks
//     on the network: it builds the report, redacts it, and queues
//     its JSON. The shell persists the queue (one <id>.json per
//     report in bug-reports/) and flush() POSTs oldest-first,
//     dropping a report only on a 2xx.
//   * Transport: the public Vercel ingest
//     https://linkpoint-reports.vercel.app/report (bot token lives
//     server-side only; the app ships just the URL). Until that
//     endpoint is live (Vercel reconnect still awaited from Joe),
//     flush fails honestly and reports stay queued on-device —
//     capture + queue work from day one, delivery starts the day
//     the endpoint deploys.
//
// UNVERIFIED-ON-WINDOWS: the Win32 half (WinHTTP POST, vectored
// handler, %LOCALAPPDATA% paths) has never been compiled with MSVC
// or run on Windows. The platform-independent logic is harness-
// proven on Linux; the Windows code is written against the Win32
// docs and labelled here.
#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace lpoculus {

// ---------------------------------------------------------------------
// Log buffer + facade
// ---------------------------------------------------------------------

// Thread-safe ring buffer (mutex, the same shape as the core's
// seam-#8 lock): keeps the last kCapacity lines so a crash report
// can carry the tail of what the viewer was doing when it died.
class LogBuffer {
public:
    static constexpr std::size_t kCapacity = 300;
    static constexpr std::size_t kTailLines = 200;

    void add(std::string line);
    // The last n lines, oldest first.
    std::vector<std::string> tail(std::size_t n = kTailLines) const;
    std::size_t size() const;
    void clear();

private:
    mutable std::mutex mutex_;
    std::vector<std::string> lines_;  // oldest first; trimmed to capacity
};

// The one log facade every part of the shell writes through.
// Lines go to the buffer AND, when a log file is set, are appended
// (and flushed) to it — the buffer is the report's source, not a
// replacement for the on-disk log. Never put chat/IM content or
// credentials in here; the redactor is the second line of defence,
// not the first.
class LpLog {
public:
    static void set_log_file(const std::string& path);  // "" disables
    static void i(const std::string& tag, const std::string& message);
    static void w(const std::string& tag, const std::string& message);
    static void e(const std::string& tag, const std::string& message);
    static LogBuffer& buffer();

    // The last n lines of the on-disk log file, oldest first —
    // the crash report's tail when the in-memory buffer died with
    // the process. Empty when the file is missing/unreadable.
    static std::vector<std::string> tail_from_log_file(
        const std::string& path, std::size_t n = LogBuffer::kTailLines);
};

// ---------------------------------------------------------------------
// Redactor
// ---------------------------------------------------------------------

// Strips secrets from any text before it enters a bug report.
// Same rules as the Kotlin core: key-shaped assignments
// (password/token/secret/api_key/session-id/secure-session-id,
// `=`/`:`/quoted forms), Authorization: headers (up to two tokens),
// and map keys that name a secret. Deliberately narrow — ordinary
// log text and stack traces survive untouched.
class ReportRedactor {
public:
    static constexpr const char* kRedacted = "REDACTED";
    static std::string redact(const std::string& text);
    static std::vector<std::string> redact_lines(
        const std::vector<std::string>& lines);
    static std::map<std::string, std::string> redact_map(
        const std::map<std::string, std::string>& map);
};

// ---------------------------------------------------------------------
// Report (schema v1) + JSON
// ---------------------------------------------------------------------

enum class BugReportKind { kCrash, kError, kManual };

struct BugReport {
    static constexpr int kSchema = 1;
    std::string id;
    long long epoch_ms = 0;
    std::string platform;     // "windows" on this shell
    std::string app_version;  // real stamped build version
    BugReportKind kind = BugReportKind::kError;
    std::string title;
    std::string detail;  // message + stack trace, redacted
    // The log buffer's tail at capture time, redacted, oldest first.
    std::vector<std::string> log_tail;
    // Small shell-curated map (grid, region, avatar name). NEVER
    // credentials, session keys, or chat content.
    std::map<std::string, std::string> context;
};

// Minimal JSON for the schema above (escaping per RFC 8259; the
// ingest function only needs valid JSON, not a full parser).
std::string bug_report_json(const BugReport& report);
// Extracts the "id" value from a report JSON, or "" when absent /
// malformed. Used for queue dedupe and for matching sent reports
// back to their files.
std::string bug_report_id_from_json(const std::string& text);

// ---------------------------------------------------------------------
// Reporter
// ---------------------------------------------------------------------

// Builds, queues and sends BugReports. `http_post(url, body)`
// returns true only on a 2xx; a null fn means "no HTTP client in
// this build" and every flush keeps everything queued.
using HttpPostFn = std::function<bool(const std::string& url,
                                      const std::string& body)>;

class DiagnosticsReporter {
public:
    static constexpr const char* kDefaultEndpoint =
        "https://linkpoint-reports.vercel.app/report";
    static constexpr std::size_t kTitleMax = 300;
    static constexpr std::size_t kDetailMax = 24000;
    static constexpr const char* kPlatform = "windows";

    DiagnosticsReporter(HttpPostFn http, std::string endpoint,
                        std::string platform, std::string app_version,
                        LogBuffer* buffer = &LpLog::buffer());

    // Shell/session-supplied context (grid, region, avatar name).
    // Redacted at capture.
    void set_context(const std::string& key, const std::string& value);
    void clear_context();

    // "Send bug reports to Tinker automatically" (default ON —
    // Joe's order). When off, capture() queues nothing and returns "".
    void set_enabled(bool enabled);
    bool enabled() const;

    // Capture a report NOW and queue it. Synchronous, never touches
    // the network — safe to call from an uncaught-exception path.
    // Returns the report id, or "" when disabled.
    std::string capture(BugReportKind kind, const std::string& title,
                        const std::string& detail = "");
    // Same, but the log tail comes from the caller (the crash-marker
    // restore passes the on-disk log file's tail — the in-memory
    // buffer died with the crashed process).
    std::string capture_with_tail(BugReportKind kind,
                                  const std::string& title,
                                  const std::string& detail,
                                  const std::vector<std::string>& tail);

    std::size_t pending_count() const;
    // The queued reports as JSON texts — the shell persists these,
    // one file each. Oldest first.
    std::vector<std::string> pending_json() const;
    // The queued JSON for one report id, or "" when not queued.
    std::string report_json(const std::string& id) const;
    // Restore a queue the shell persisted earlier (at launch).
    // Duplicates by id are skipped.
    void restore_pending(const std::vector<std::string>& json_texts);

    // Send every queued report, oldest first. A report leaves the
    // queue only when the POST answers 2xx; any failure keeps it
    // queued for the next flush. Returns the ids that were sent,
    // so the shell can delete their files.
    std::vector<std::string> flush();

    const std::string& endpoint() const { return endpoint_; }

private:
    std::string capture_impl(BugReportKind kind, const std::string& title,
                             const std::string& detail,
                             const std::vector<std::string>& tail);

    HttpPostFn http_;
    std::string endpoint_;
    std::string platform_;
    std::string app_version_;
    LogBuffer* buffer_;
    mutable std::mutex mutex_;
    std::vector<std::string> pending_;
    std::map<std::string, std::string> context_;
    bool enabled_ = true;
    long long counter_ = 0;
};

// ---------------------------------------------------------------------
// On-disk queue (the shell's persistence seam)
// ---------------------------------------------------------------------

// bug-reports/ lives in the app's per-user data dir:
//   Windows: %LOCALAPPDATA%\Linkpoint\bug-reports
//   Linux console build: ~/.local/share/linkpoint/bug-reports
// (the spec's Linux path; the Windows path is the spec's
// %LOCALAPPDATA% leg). Falls back to ./bug-reports when the home
// dir cannot be found. One <id>.json per report.
std::string default_report_dir();
// The mirrored log file: <parent of the report dir>/linkpoint-oculus.log
std::string default_log_file();
bool ensure_report_dir(const std::string& dir);
bool save_report(const std::string& dir, const std::string& id,
                 const std::string& json);
bool remove_report(const std::string& dir, const std::string& id);
// Every *.json in the dir, oldest filename first (ids sort by
// epoch, so filename order is capture order).
std::vector<std::string> load_pending_reports(const std::string& dir);

// ---------------------------------------------------------------------
// Crash markers + handlers
// ---------------------------------------------------------------------

// Writes a small marker file (dir/crash-marker.txt) naming what
// killed the process. Called from crash handlers only — it uses
// no allocation on the POSIX path (open/write/close on a fixed
// buffer) and plain Win32 file calls on Windows.
bool write_crash_marker(const std::string& dir, const char* what);
// At startup: if a marker exists, capture a CRASH report from it
// (detail = marker content, tail = the on-disk log file's tail),
// persist the report, delete the marker. Returns true when a
// report was captured.
bool restore_crash_marker(const std::string& dir,
                          const std::string& log_file,
                          DiagnosticsReporter& reporter);
// Installs the platform crash capture for this process: vectored
// handler + set_terminate on Windows; signal handlers
// (SIGSEGV/SIGABRT/SIGFPE/SIGILL/SIGBUS) + set_terminate
// elsewhere. Handlers write the marker and chain to the default
// behaviour — they never allocate, never capture, never flush.
void install_crash_handlers(const std::string& dir);

#if defined(_WIN32)
// The Windows HTTP leg: POSTs `body` to an https URL with WinHTTP
// and returns true only on a 2xx status. UNVERIFIED-ON-WINDOWS:
// written against the WinHTTP docs, never compiled with MSVC.
// Linked from src/http_winhttp.cpp (winhttp.lib).
bool winhttp_post(const std::string& url, const std::string& body);
#endif

}  // namespace lpoculus
