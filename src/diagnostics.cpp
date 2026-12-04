// diagnostics.cpp — implementation of diagnostics.h.
//
// The redaction rules mirror the Kotlin core (ReportRedactor.kt)
// exactly: same key list, same separator shapes, same
// Authorization handling (up to two tokens). The JSON writer is
// hand-rolled for the v1 schema only — the ingest function needs
// valid JSON, and a full parser would be dead weight in a shell.
#include "linkpoint_oculus/diagnostics.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <random>
#include <sstream>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
#endif

#include <filesystem>

namespace lpoculus {
namespace {

long long now_epoch_ms() {
    return static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
}

std::string random_hex() {
    static std::mt19937 rng(
        static_cast<unsigned>(now_epoch_ms() & 0xffffffffULL) ^
        static_cast<unsigned>(std::random_device{}()));
    static std::mutex rng_mutex;
    std::lock_guard<std::mutex> lock(rng_mutex);
    std::ostringstream out;
    out.width(6);
    out.fill('0');
    out << std::hex << (rng() & 0xffffff);
    return out.str();
}

bool ci_equal_at(const std::string& s, std::size_t pos, const char* key) {
    const std::size_t len = std::strlen(key);
    if (pos + len > s.size()) return false;
    for (std::size_t i = 0; i < len; ++i) {
        const char a = s[pos + i];
        const char b = key[i];
        const char al = (a >= 'A' && a <= 'Z') ? static_cast<char>(a + 32) : a;
        const char bl = (b >= 'A' && b <= 'Z') ? static_cast<char>(b + 32) : b;
        if (al != bl) return false;
    }
    return true;
}

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// The secret-key list from the Kotlin core, longest first so a
// "secure-session-id" hit is not shadowed by "session-id".
const char* kSecretKeys[] = {
    "secure-session-id", "secure_session_id", "secure session id",
    "session-id",        "session_id",        "session id",
    "password",          "passwd",            "pwd",
    "token",             "secret",
    "api-key",           "api_key",           "api key",
};

bool is_secret_key(const std::string& key) {
    std::string lower = key;
    for (char& c : lower)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    for (const char* k : kSecretKeys)
        if (lower.find(k) != std::string::npos) return true;
    return false;
}

bool is_value_char(char c) {
    return !is_space(c) && c != '"' && c != '\'' && c != '&' && c != ',' &&
           c != ']';
}

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (const unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

const char* kind_name(BugReportKind kind) {
    switch (kind) {
        case BugReportKind::kCrash: return "CRASH";
        case BugReportKind::kManual: return "MANUAL";
        default: return "ERROR";
    }
}

// The marker path the crash handlers write to. Set once by
// install_crash_handlers; the POSIX handler reads it without
// allocation (fixed-size copy at install time).
char g_marker_path[1024] = "";

void set_marker_path(const std::string& dir) {
    const std::string path = (std::filesystem::path(dir) / "crash-marker.txt")
                                 .string();
    std::strncpy(g_marker_path, path.c_str(), sizeof(g_marker_path) - 1);
    g_marker_path[sizeof(g_marker_path) - 1] = '\0';
}

bool write_marker_text(const char* what) {
    if (g_marker_path[0] == '\0' || !what) return false;
    char buf[1024];
    const int n = std::snprintf(buf, sizeof(buf), "%s\n%lld\n", what,
                                now_epoch_ms());
    if (n <= 0) return false;
#if defined(_WIN32)
    HANDLE h = CreateFileA(g_marker_path, GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const BOOL ok = WriteFile(h, buf, static_cast<DWORD>(n), &written, nullptr);
    CloseHandle(h);
    return ok != FALSE && written == static_cast<DWORD>(n);
#else
    const int fd = ::open(g_marker_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return false;
    const ssize_t w = ::write(fd, buf, static_cast<std::size_t>(n));
    ::close(fd);
    return w == n;
#endif
}

#if !defined(_WIN32)
void signal_handler(int sig) {
    const char* name = "signal";
    switch (sig) {
        case SIGSEGV: name = "SIGSEGV"; break;
        case SIGABRT: name = "SIGABRT"; break;
        case SIGFPE: name = "SIGFPE"; break;
        case SIGILL: name = "SIGILL"; break;
        case SIGBUS: name = "SIGBUS"; break;
        default: break;
    }
    write_marker_text(name);
    std::signal(sig, SIG_DFL);
    ::raise(sig);
}
#else
LONG WINAPI vectored_handler(EXCEPTION_POINTERS* info) {
    char what[64];
    std::snprintf(what, sizeof(what), "exception 0x%08lx",
                  static_cast<unsigned long>(info->ExceptionRecord
                                                 ->ExceptionCode));
    write_marker_text(what);
    return EXCEPTION_CONTINUE_SEARCH;  // chain to the default behaviour
}
#endif

void terminate_handler() {
    write_marker_text("terminate");
    std::abort();
}

}  // namespace

// ---------------------------------------------------------------------
// LogBuffer
// ---------------------------------------------------------------------

void LogBuffer::add(std::string line) {
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.push_back(std::move(line));
    while (lines_.size() > kCapacity) lines_.erase(lines_.begin());
}

std::vector<std::string> LogBuffer::tail(std::size_t n) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (n >= lines_.size()) return lines_;
    return std::vector<std::string>(lines_.end() -
                                        static_cast<std::ptrdiff_t>(n),
                                    lines_.end());
}

std::size_t LogBuffer::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lines_.size();
}

void LogBuffer::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.clear();
}

// ---------------------------------------------------------------------
// LpLog
// ---------------------------------------------------------------------

namespace {

struct LpLogState {
    LogBuffer buffer;
    std::mutex mutex;
    std::ofstream file;
};

LpLogState& lp_log_state() {
    static LpLogState state;
    return state;
}

void lp_log_add(const std::string& line) {
    LpLogState& state = lp_log_state();
    state.buffer.add(line);
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.file.is_open()) {
        state.file << line << '\n';
        state.file.flush();
    }
}

}  // namespace

void LpLog::set_log_file(const std::string& path) {
    LpLogState& state = lp_log_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.file.is_open()) state.file.close();
    if (!path.empty()) state.file.open(path, std::ios::app);
}

void LpLog::i(const std::string& tag, const std::string& message) {
    lp_log_add("I/" + tag + ": " + message);
}

void LpLog::w(const std::string& tag, const std::string& message) {
    lp_log_add("W/" + tag + ": " + message);
}

void LpLog::e(const std::string& tag, const std::string& message) {
    lp_log_add("E/" + tag + ": " + message);
}

LogBuffer& LpLog::buffer() { return lp_log_state().buffer; }

std::vector<std::string> LpLog::tail_from_log_file(const std::string& path,
                                                   std::size_t n) {
    std::ifstream in(path);
    if (!in) return {};
    std::deque<std::string> last;
    std::string line;
    while (std::getline(in, line)) {
        last.push_back(line);
        while (last.size() > n) last.pop_front();
    }
    return std::vector<std::string>(last.begin(), last.end());
}

// ---------------------------------------------------------------------
// ReportRedactor
// ---------------------------------------------------------------------

std::string ReportRedactor::redact(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    const std::size_t n = text.size();
    while (i < n) {
        // Authorization: <one or two tokens> -> Authorization: REDACTED
        if (ci_equal_at(text, i, "authorization")) {
            std::size_t j = i + std::strlen("authorization");
            std::size_t k = j;
            while (k < n && is_space(text[k])) ++k;
            if (k < n && text[k] == ':') {
                ++k;
                while (k < n && is_space(text[k])) ++k;
                std::size_t v = k;
                int tokens = 0;
                while (v < n && tokens < 2) {
                    while (v < n && !is_space(text[v])) ++v;
                    ++tokens;
                    std::size_t w = v;
                    while (w < n && is_space(text[w])) ++w;
                    if (w >= n || is_space(text[w])) break;
                    if (tokens >= 2) break;
                    v = w;
                }
                if (v > k) {
                    out.append(text, i, k - i);
                    out += kRedacted;
                    i = v;
                    continue;
                }
            }
        }
        // secret-key assignment -> key<separator>REDACTED
        bool matched = false;
        for (const char* key : kSecretKeys) {
            const std::size_t key_len = std::strlen(key);
            if (!ci_equal_at(text, i, key)) continue;
            std::size_t j = i + key_len;
            // The separator, mirroring the Kotlin core's two
            // alternatives: [spaces][quote][spaces](:|=)[spaces][quote],
            // or one-or-more spaces then a quote (api_key "value").
            std::size_t sep_end = j;
            bool has_sep = false;
            {
                std::size_t p = j;
                while (p < n && is_space(text[p])) ++p;
                if (p < n && (text[p] == '"' || text[p] == '\'')) ++p;
                while (p < n && is_space(text[p])) ++p;
                if (p < n && (text[p] == ':' || text[p] == '=')) {
                    ++p;
                    while (p < n && is_space(text[p])) ++p;
                    if (p < n && (text[p] == '"' || text[p] == '\'')) ++p;
                    sep_end = p;
                    has_sep = true;
                }
            }
            if (!has_sep) {
                std::size_t p = j;
                if (p < n && is_space(text[p])) {
                    while (p < n && is_space(text[p])) ++p;
                    if (p < n && (text[p] == '"' || text[p] == '\'')) {
                        ++p;
                        sep_end = p;
                        has_sep = true;
                    }
                }
            }
            if (!has_sep) break;
            std::size_t v = sep_end;
            while (v < n && is_value_char(text[v])) ++v;
            if (v == sep_end) break;  // key with no value: leave alone
            out.append(text, i, sep_end - i);
            out += kRedacted;
            i = v;
            matched = true;
            break;
        }
        if (matched) continue;
        out += text[i];
        ++i;
    }
    return out;
}

std::vector<std::string> ReportRedactor::redact_lines(
    const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    out.reserve(lines.size());
    for (const std::string& line : lines) out.push_back(redact(line));
    return out;
}

std::map<std::string, std::string> ReportRedactor::redact_map(
    const std::map<std::string, std::string>& map) {
    std::map<std::string, std::string> out;
    for (const auto& kv : map) {
        out[kv.first] =
            is_secret_key(kv.first) ? kRedacted : redact(kv.second);
    }
    return out;
}

// ---------------------------------------------------------------------
// BugReport JSON
// ---------------------------------------------------------------------

std::string bug_report_json(const BugReport& r) {
    std::ostringstream out;
    out << "{\"schema\":" << BugReport::kSchema << ",\"id\":\""
        << json_escape(r.id) << "\",\"epochMs\":" << r.epoch_ms
        << ",\"platform\":\"" << json_escape(r.platform)
        << "\",\"appVersion\":\"" << json_escape(r.app_version)
        << "\",\"kind\":\"" << kind_name(r.kind) << "\",\"title\":\""
        << json_escape(r.title) << "\",\"detail\":\""
        << json_escape(r.detail) << "\",\"logTail\":[";
    bool first = true;
    for (const std::string& line : r.log_tail) {
        if (!first) out << ',';
        first = false;
        out << '"' << json_escape(line) << '"';
    }
    out << "],\"context\":{";
    first = true;
    for (const auto& kv : r.context) {
        if (!first) out << ',';
        first = false;
        out << '"' << json_escape(kv.first) << "\":\""
            << json_escape(kv.second) << '"';
    }
    out << "}}";
    return out.str();
}

std::string bug_report_id_from_json(const std::string& text) {
    // Minimal extraction: find "id":"..." and unescape it.
    const std::string key = "\"id\"";
    std::size_t pos = text.find(key);
    if (pos == std::string::npos) return "";
    pos += key.size();
    while (pos < text.size() && is_space(text[pos])) ++pos;
    if (pos >= text.size() || text[pos] != ':') return "";
    ++pos;
    while (pos < text.size() && is_space(text[pos])) ++pos;
    if (pos >= text.size() || text[pos] != '"') return "";
    ++pos;
    std::string id;
    while (pos < text.size() && text[pos] != '"') {
        if (text[pos] == '\\' && pos + 1 < text.size()) {
            ++pos;
            switch (text[pos]) {
                case 'n': id += '\n'; break;
                case 'r': id += '\r'; break;
                case 't': id += '\t'; break;
                default: id += text[pos]; break;
            }
        } else {
            id += text[pos];
        }
        ++pos;
    }
    return id;
}

// ---------------------------------------------------------------------
// DiagnosticsReporter
// ---------------------------------------------------------------------

DiagnosticsReporter::DiagnosticsReporter(HttpPostFn http, std::string endpoint,
                                         std::string platform,
                                         std::string app_version,
                                         LogBuffer* buffer)
    : http_(std::move(http)),
      endpoint_(std::move(endpoint)),
      platform_(std::move(platform)),
      app_version_(std::move(app_version)),
      buffer_(buffer) {}

void DiagnosticsReporter::set_context(const std::string& key,
                                      const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    context_[key] = value;
}

void DiagnosticsReporter::clear_context() {
    std::lock_guard<std::mutex> lock(mutex_);
    context_.clear();
}

void DiagnosticsReporter::set_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    enabled_ = enabled;
}

bool DiagnosticsReporter::enabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return enabled_;
}

std::string DiagnosticsReporter::capture(BugReportKind kind,
                                         const std::string& title,
                                         const std::string& detail) {
    return capture_impl(kind, title, detail, buffer_->tail());
}

std::string DiagnosticsReporter::capture_with_tail(
    BugReportKind kind, const std::string& title, const std::string& detail,
    const std::vector<std::string>& tail) {
    return capture_impl(kind, title, detail, tail);
}

std::string DiagnosticsReporter::capture_impl(
    BugReportKind kind, const std::string& title, const std::string& detail,
    const std::vector<std::string>& tail) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!enabled_) return "";
    }
    const long long now = now_epoch_ms();
    std::string id;
    std::map<std::string, std::string> ctx;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++counter_;
        id = std::to_string(now) + "-" + platform_ + "-" +
             std::to_string(counter_) + "-" + random_hex();
        ctx = context_;
    }
    BugReport report;
    report.id = id;
    report.epoch_ms = now;
    report.platform = platform_;
    report.app_version = app_version_;
    report.kind = kind;
    report.title = ReportRedactor::redact(title).substr(0, kTitleMax);
    report.detail = ReportRedactor::redact(detail).substr(0, kDetailMax);
    report.log_tail = ReportRedactor::redact_lines(tail);
    report.context = ReportRedactor::redact_map(ctx);
    const std::string json = bug_report_json(report);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_.push_back(json);
    }
    return id;
}

std::size_t DiagnosticsReporter::pending_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pending_.size();
}

std::vector<std::string> DiagnosticsReporter::pending_json() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pending_;
}

std::string DiagnosticsReporter::report_json(const std::string& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const std::string& json : pending_)
        if (bug_report_id_from_json(json) == id) return json;
    return "";
}

void DiagnosticsReporter::restore_pending(
    const std::vector<std::string>& json_texts) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> have;
    for (const std::string& json : pending_)
        have.push_back(bug_report_id_from_json(json));
    for (const std::string& text : json_texts) {
        const std::string id = bug_report_id_from_json(text);
        if (id.empty()) continue;
        if (std::find(have.begin(), have.end(), id) != have.end()) continue;
        have.push_back(id);
        pending_.push_back(text);
    }
}

std::vector<std::string> DiagnosticsReporter::flush() {
    std::vector<std::string> sent;
    while (true) {
        std::string next;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pending_.empty()) break;
            next = pending_.front();
        }
        bool ok = false;
        if (http_) {
            try {
                ok = http_(endpoint_, next);
            } catch (...) {
                ok = false;
            }
        }
        if (!ok) break;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto it = std::find(pending_.begin(), pending_.end(), next);
            if (it != pending_.end()) pending_.erase(it);
        }
        sent.push_back(bug_report_id_from_json(next));
    }
    return sent;
}

// ---------------------------------------------------------------------
// On-disk queue
// ---------------------------------------------------------------------

std::string default_report_dir() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" / "bug-reports")
            .string();
    }
    return "bug-reports";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "bug-reports")
            .string();
    }
    return "bug-reports";
#endif
}

std::string default_log_file() {
    return (std::filesystem::path(default_report_dir()).parent_path() /
            "linkpoint-oculus.log")
        .string();
}

bool ensure_report_dir(const std::string& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return !ec;
}

bool save_report(const std::string& dir, const std::string& id,
                 const std::string& json) {
    if (!ensure_report_dir(dir)) return false;
    const std::filesystem::path path =
        std::filesystem::path(dir) / (id + ".json");
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << json;
    out.flush();
    return static_cast<bool>(out);
}

bool remove_report(const std::string& dir, const std::string& id) {
    std::error_code ec;
    return std::filesystem::remove(
        std::filesystem::path(dir) / (id + ".json"), ec);
}

std::vector<std::string> load_pending_reports(const std::string& dir) {
    std::vector<std::string> out;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return out;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && entry.path().extension() == ".json")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    for (const auto& path : files) {
        std::ifstream in(path);
        if (!in) continue;
        std::ostringstream ss;
        ss << in.rdbuf();
        out.push_back(ss.str());
    }
    return out;
}

// ---------------------------------------------------------------------
// Crash markers + handlers
// ---------------------------------------------------------------------

bool write_crash_marker(const std::string& dir, const char* what) {
    set_marker_path(dir);
    return write_marker_text(what);
}

bool restore_crash_marker(const std::string& dir,
                          const std::string& log_file,
                          DiagnosticsReporter& reporter) {
    const std::filesystem::path marker =
        std::filesystem::path(dir) / "crash-marker.txt";
    std::ifstream in(marker);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string detail = ss.str();
    in.close();
    const std::vector<std::string> tail =
        LpLog::tail_from_log_file(log_file);
    const std::string id =
        reporter.capture_with_tail(BugReportKind::kCrash,
                                   "Viewer crashed on the previous run",
                                   detail, tail);
    if (id.empty()) return false;  // reporting disabled: drop the marker
    const std::string json = reporter.report_json(id);
    if (!json.empty()) save_report(dir, id, json);
    std::error_code ec;
    std::filesystem::remove(marker, ec);
    return true;
}

void install_crash_handlers(const std::string& dir) {
    set_marker_path(dir);
    ensure_report_dir(dir);
    std::set_terminate(terminate_handler);
#if defined(_WIN32)
    AddVectoredExceptionHandler(1, vectored_handler);
#else
    std::signal(SIGSEGV, signal_handler);
    std::signal(SIGABRT, signal_handler);
    std::signal(SIGFPE, signal_handler);
    std::signal(SIGILL, signal_handler);
    std::signal(SIGBUS, signal_handler);
#endif
}

}  // namespace lpoculus
