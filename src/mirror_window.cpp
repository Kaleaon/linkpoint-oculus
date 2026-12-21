// mirror_window.cpp — plain Win32 mirror window (M1 skeleton).
// UNVERIFIED-ON-WINDOWS: written against the Win32 documentation on
// a Linux VM; it has not been compiled with MSVC yet. The login
// wiring below (LoginController + WM_APP+1) is the same shape the
// Linux harness proves against the mock base library — only the
// Win32 message-pump half is unverified.
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "linkpoint_oculus/diagnostics.h"
#include "linkpoint_oculus/diagnostics_prefs.h"
#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/mirror_window.h"
#include "linkpoint_oculus/tos_acceptance.h"

namespace lpoculus {
namespace {

constexpr int kIdUsername = 101;
constexpr int kIdPassword = 102;
constexpr int kIdGrid = 103;
constexpr int kIdLogin = 104;
constexpr int kIdProbe = 105;
constexpr int kIdReport = 106;
constexpr int kIdAutoSend = 107;
constexpr int kIdTos = 108;
constexpr int kIdTerms = 109;
constexpr int kIdDisclosure = 110;

// Posted by the LoginController callback (worker thread) when a
// login finishes; lparam owns a heap LoginOutcome, freed by the
// window proc. PostMessage is the only thing the callback does —
// it never touches a HWND itself.
constexpr UINT kMsgLoginDone = WM_APP + 1;

std::string g_probe_summary;
std::string g_base_summary;
std::string g_report_dir;
std::string g_grid_key;
HWND g_hwnd = nullptr;
HWND g_status = nullptr;
HWND g_username = nullptr;
HWND g_password = nullptr;
HWND g_grid = nullptr;
HWND g_login_button = nullptr;
HWND g_auto_send = nullptr;
HWND g_tos = nullptr;
HWND g_terms = nullptr;
LoginController* g_login = nullptr;  // owned by run_mirror_window
BaseBridge* g_base = nullptr;        // owned by wWinMain/main
TosAcceptance* g_tos_acceptance = nullptr;  // owned by run_mirror_window
DiagnosticsPrefs* g_prefs = nullptr;  // owned by wWinMain
DiagnosticsReporter* g_reporter = nullptr;  // owned by wWinMain/main

void set_status(const std::string& text);  // defined below, used here

// Flushes the report queue on a background thread and deletes the
// files of the reports the endpoint accepted. Never called on the
// UI thread's message path directly — always via std::thread.
void flush_reports_async() {
    if (!g_reporter) return;
    DiagnosticsReporter* reporter = g_reporter;
    const std::string dir = g_report_dir;
    std::thread([reporter, dir] {
        const std::vector<std::string> sent = reporter->flush();
        for (const std::string& id : sent) remove_report(dir, id);
    }).detach();
}

void on_report_clicked() {
    if (!g_reporter) {
        set_status("Diagnostics are not initialised in this build.");
        return;
    }
    const std::string id = g_reporter->capture(
        BugReportKind::kManual, "Manual bug report from the mirror window");
    if (id.empty()) {
        set_status("Bug reports are turned off — tick \"Send bug reports "
                   "automatically\" to send one.");
        return;
    }
    const std::string json = g_reporter->report_json(id);
    if (!json.empty()) save_report(g_report_dir, id, json);
    LpLog::i("diagnostics", "manual bug report queued (" + id + ")");
    set_status("Bug report queued (" + id + ") — sending in the background.");
    flush_reports_async();
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(),
                                      static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                        out.data(), n);
    return out;
}

std::string narrow(const std::wstring& s) {
    if (s.empty()) return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(),
                                      static_cast<int>(s.size()), nullptr, 0,
                                      nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                        out.data(), n, nullptr, nullptr);
    return out;
}

std::string control_text(HWND control) {
    const int n = GetWindowTextLengthW(control);
    if (n <= 0) return "";
    std::wstring buf(static_cast<std::size_t>(n) + 1, L'\0');
    GetWindowTextW(control, buf.data(), n + 1);
    buf.resize(static_cast<std::size_t>(n));
    return narrow(buf);
}

void set_status(const std::string& text) {
    if (g_status) SetWindowTextW(g_status, widen(text).c_str());
}

void set_login_enabled(bool enabled) {
    if (g_login_button) EnableWindow(g_login_button, enabled ? TRUE : FALSE);
    if (g_username) EnableWindow(g_username, enabled ? TRUE : FALSE);
    if (g_password) EnableWindow(g_password, enabled ? TRUE : FALSE);
    if (g_grid) EnableWindow(g_grid, enabled ? TRUE : FALSE);
}

// Grid keys match the order the combo box is filled in WM_CREATE.
const char* current_grid_key() {
    static const char* kGridKeys[] = {kGridAgni, kGridAditi, kGridOsgrid,
                                      kGridKitely, kGridLocal};
    const LRESULT sel = SendMessageW(g_grid, CB_GETCURSEL, 0, 0);
    return (sel >= 0 && sel < static_cast<LRESULT>(std::size(kGridKeys)))
               ? kGridKeys[sel]
               : kGridAgni;
}

// Re-reads the ToS state for the selected grid: the checkbox shows
// that grid's persisted acceptance, the terms line shows the grid's
// ToS link (or the fallback line when it has none), and the Log in
// button is enabled only when the box is ticked for THIS grid —
// the first half of the login gate (LoginController's
// kTosNotAccepted refusal is the second). Never re-enables the
// button while a login is running.
void refresh_tos_ui() {
    if (!g_tos_acceptance || !g_tos || !g_terms) return;
    const char* grid_key = current_grid_key();
    const bool accepted = g_tos_acceptance->tos_accepted(grid_key);
    SendMessageW(g_tos, BM_SETCHECK, accepted ? BST_CHECKED : BST_UNCHECKED,
                 0);
    // Bridge-first (M19.34): the base's lp_grid_terms_url answer
    // wins when exported; the local table is the older-DLL fallback.
    const std::string url =
        g_base ? terms_url_for(*g_base, grid_key) : terms_url(grid_key);
    if (!url.empty()) {
        SetWindowTextW(g_terms,
                       widen(std::string("Terms of Service: ") + url).c_str());
    } else {
        SetWindowTextW(
            g_terms,
            widen("Before logging in, read the Terms of Service published by " +
                  control_text(g_grid) + " on its website.")
                .c_str());
    }
    if (g_login_button && g_login &&
        g_login->state() != LoginController::State::kRunning) {
        EnableWindow(g_login_button, accepted ? TRUE : FALSE);
    }
    if (!accepted) {
        set_status("Tick \"I have read and accept the Terms of Service\" "
                   "for this grid to enable Log in.");
    }
}

HWND add_control(HWND parent, const wchar_t* cls, const wchar_t* text,
                 DWORD style, int x, int y, int w, int h, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w,
                           h, parent, reinterpret_cast<HMENU>(
                                          static_cast<INT_PTR>(id)),
                           GetModuleHandleW(nullptr), nullptr);
}

void on_login_clicked() {
    if (!g_login) {
        set_status("Login wiring: no login controller in this build.");
        return;
    }
    const std::string username = control_text(g_username);
    const std::string password = control_text(g_password);
    if (username.empty() || password.empty()) {
        set_status("Type a username and password first.");
        return;
    }
    // Grid keys match the order the combo box is filled in WM_CREATE.
    const char* grid_key = current_grid_key();
    const std::string grid_url =
        std::string(grid_key) == kGridLocal ? "http://127.0.0.1:9000/" : "";
    g_grid_key = grid_key;
    // The username and grid go to the log; the password never does.
    LpLog::i("login", "Login started for " + username + " on grid " +
                          grid_key);

    LpLoginRequest req{};
    req.grid_key = grid_key;
    req.grid_login_url = grid_url.empty() ? nullptr : grid_url.c_str();
    req.username = username.c_str();
    req.password = password.c_str();
    req.start = "last";
    req.mfa_token = "";
    req.mfa_hash = "";
    req.device_id = "linkpoint-oculus";
    req.platform = "Windows";
    req.platform_version = "10";
    req.viewer_version = "0.1.0";
    // From real in-app user action only, never hardcoded: the ToS
    // box ticked for THIS grid (persisted), and the grid's critical
    // message shown this session (after a `critical` refusal).
    // The controller refuses the start outright when
    // tos_accepted == 0 — the button is already disabled then, so
    // this is the backstop, not the gate.
    const bool tos_ok =
        g_tos_acceptance && g_tos_acceptance->tos_accepted(grid_key);
    const bool critical_ok =
        g_tos_acceptance && g_tos_acceptance->critical_shown(grid_key);
    if (!tos_ok) {
        set_status("Please read and accept this grid's Terms of Service "
                   "on the login screen before logging in.");
        return;
    }
    req.tos_accepted = 1;
    req.critical_read = critical_ok ? 1 : 0;

    // start() copies every string, so these locals may die here.
    const bool started = g_login->start(
        req, [](const LoginOutcome& outcome) {
            // Worker thread: hand the outcome to the UI thread.
            auto* owned = new LoginOutcome(outcome);
            PostMessageW(g_hwnd, kMsgLoginDone, 0,
                         reinterpret_cast<LPARAM>(owned));
        });
    if (!started) {
        if (g_login->state() == LoginController::State::kNotLinked) {
            set_status("Login unavailable: linkpoint-base DLL is not "
                       "linked — copy linkpoint_base.dll beside the exe.");
        } else if (g_login->state() ==
                   LoginController::State::kTosNotAccepted) {
            set_status("Please read and accept this grid's Terms of "
                       "Service on the login screen before logging in.");
        } else {
            set_status("A login is already running.");
        }
        return;
    }
    set_login_enabled(false);
    set_status("Logging in as " + username + " — please wait…");
}

void on_login_done(LoginOutcome* outcome) {
    std::unique_ptr<LoginOutcome> owned(outcome);
    set_login_enabled(true);
    if (!owned) {
        set_status("Login finished with no result — see the log.");
        return;
    }
    if (owned->status == BaseBridge::Status::kOk) {
        set_status("Logged in as " + std::string(owned->result.first_name) +
                   " " + owned->result.last_name + " — region " +
                   std::to_string(owned->result.region_x) + "," +
                   std::to_string(owned->result.region_y) +
                   " — VR session starts in M2.");
        LpLog::i("login", "Login succeeded — region " +
                              std::to_string(owned->result.region_x) + "," +
                              std::to_string(owned->result.region_y));
        if (g_reporter) {
            // Report context is shell-curated and credential-free:
            // grid + region only. Then flush: a crashed run's queue
            // goes out right after login (spec duty 3).
            g_reporter->set_context("grid", g_grid_key);
            g_reporter->set_context(
                "region", std::to_string(owned->result.region_x) + "," +
                              std::to_string(owned->result.region_y));
            flush_reports_async();
        }
    } else if (owned->error_code == "critical_message") {
        // The grid has a critical message that must be read before
        // logging in. The base's error text IS the message (TPV fix:
        // label + " " + the grid's text verbatim), so showing it
        // here is the read — record the grid for this session and
        // the retry may assert critical_read = 1.
        if (g_tos_acceptance) {
            g_tos_acceptance->mark_critical_shown(g_grid_key.c_str());
        }
        set_status(owned->error +
                   " — Log in again to continue.");
        LpLog::w("login", "critical message shown for grid " + g_grid_key);
    } else if (owned->mfa_required) {
        set_status(owned->error +
                   " (MFA code entry arrives with the in-VR keyboard.)");
        LpLog::w("login", "grid refused login: MFA required");
    } else if (owned->error_code == "terms") {
        // Should not happen — the button is disabled and the
        // controller refuses until the box is ticked — but the grid
        // can still refuse (e.g. its terms changed), so say so
        // plainly instead of the generic failure line.
        set_status("The grid requires you to accept its Terms of "
                   "Service — tick the box above and try again.");
        LpLog::w("login", "grid refused login: terms not accepted");
    } else {
        set_status("Login failed: " + owned->error + " (" +
                   owned->error_code +
                   ") — check the username, password, and grid.");
        LpLog::w("login", "Login failed (" + owned->error_code + ")");
    }
}

LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
        case WM_CREATE: {
            g_hwnd = hwnd;
            add_control(hwnd, L"STATIC", L"Linkpoint — Oculus Rift viewer (M1)",
                        0, 16, 12, 460, 20, 0);
            add_control(hwnd, L"STATIC", L"Username:", 0, 16, 48, 80, 20, 0);
            g_username = add_control(hwnd, L"EDIT", L"",
                                     WS_BORDER | ES_AUTOHSCROLL, 100, 46,
                                     260, 22, kIdUsername);
            add_control(hwnd, L"STATIC", L"Password:", 0, 16, 76, 80, 20, 0);
            g_password = add_control(hwnd, L"EDIT", L"",
                                     WS_BORDER | ES_PASSWORD, 100, 74,
                                     260, 22, kIdPassword);
            add_control(hwnd, L"STATIC", L"Grid:", 0, 16, 104, 80, 20, 0);
            g_grid = add_control(hwnd, L"COMBOBOX", L"",
                                 CBS_DROPDOWNLIST | WS_VSCROLL, 100, 102, 260,
                                 120, kIdGrid);
            const wchar_t* grids[] = {L"Second Life (agni)", L"SL Beta (aditi)",
                                      L"OSgrid", L"Kitely", L"Local OpenSim"};
            for (const wchar_t* g : grids)
                SendMessageW(g_grid, CB_ADDSTRING, 0,
                             reinterpret_cast<LPARAM>(g));
            SendMessageW(g_grid, CB_SETCURSEL, 0, 0);
            g_login_button =
                add_control(hwnd, L"BUTTON", L"Log in (via linkpoint-base)", 0,
                            100, 134, 260, 28, kIdLogin);
            add_control(hwnd, L"BUTTON", L"Re-check headset", 0, 372, 134, 140,
                        28, kIdProbe);
            add_control(hwnd, L"BUTTON", L"Send bug report now", 0, 372, 168,
                        140, 28, kIdReport);
            // ToS acceptance (TPV rule): the Log in button stays
            // disabled until this box is ticked for the selected
            // grid. The terms line shows the grid's ToS link, or
            // the fallback line when the grid publishes none.
            g_tos = add_control(hwnd, L"BUTTON",
                                L"I have read and accept the Terms of Service",
                                BS_AUTOCHECKBOX, 16, 168, 340, 20, kIdTos);
            g_terms = add_control(hwnd, L"STATIC", L"", 0, 16, 192, 496, 32,
                                  kIdTerms);
            add_control(hwnd, L"STATIC", widen(kNotLindenLabDisclosure).c_str(),
                        0, 16, 228, 496, 32, kIdDisclosure);
            g_auto_send = add_control(hwnd, L"BUTTON",
                                      L"Send bug reports automatically",
                                      BS_AUTOCHECKBOX, 16, 264, 260, 20,
                                      kIdAutoSend);
            // Reflects the persisted toggle (default ON, Joe's
            // order): main() already applied it to the reporter, so
            // the checkbox reads the reporter's state and the prefs
            // only decide the fallback when the reporter is absent.
            const bool auto_send =
                g_reporter ? g_reporter->enabled()
                           : (g_prefs ? g_prefs->auto_send() : true);
            SendMessageW(g_auto_send, BM_SETCHECK,
                         auto_send ? BST_CHECKED : BST_UNCHECKED, 0);
            g_status = add_control(hwnd, L"STATIC",
                                   widen(g_probe_summary + "\n" + g_base_summary)
                                       .c_str(),
                                   0, 16, 288, 496, 60, 0);
            refresh_tos_ui();
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wparam) == kIdLogin) {
                on_login_clicked();
                return 0;
            }
            if (LOWORD(wparam) == kIdGrid &&
                HIWORD(wparam) == CBN_SELCHANGE) {
                // Switching grids re-reads that grid's acceptance —
                // the dialog never shows Agni's acceptance while
                // Aditi is selected.
                refresh_tos_ui();
                return 0;
            }
            if (LOWORD(wparam) == kIdTos && HIWORD(wparam) == BN_CLICKED &&
                g_tos_acceptance) {
                const bool checked =
                    SendMessageW(g_tos, BM_GETCHECK, 0, 0) == BST_CHECKED;
                g_tos_acceptance->set_tos_accepted(current_grid_key(),
                                                   checked);
                LpLog::i("login",
                         std::string("ToS acceptance for grid ") +
                             current_grid_key() +
                             (checked ? " accepted" : " cleared"));
                refresh_tos_ui();
                return 0;
            }
            if (LOWORD(wparam) == kIdProbe) {
                set_status(g_probe_summary + "\n" + g_base_summary);
                return 0;
            }
            if (LOWORD(wparam) == kIdReport) {
                on_report_clicked();
                return 0;
            }
            if (LOWORD(wparam) == kIdAutoSend &&
                HIWORD(wparam) == BN_CLICKED && g_reporter) {
                const bool checked =
                    SendMessageW(g_auto_send, BM_GETCHECK, 0, 0) ==
                    BST_CHECKED;
                g_reporter->set_enabled(checked);
                if (g_prefs) g_prefs->set_auto_send(checked);  // persists
                LpLog::i("diagnostics",
                         std::string("automatic bug reports ") +
                             (checked ? "enabled" : "disabled"));
                return 0;
            }
            break;
        case kMsgLoginDone:
            on_login_done(reinterpret_cast<LoginOutcome*>(lparam));
            return 0;
        case WM_DESTROY:
            if (g_login) g_login->cancel();  // wait out any in-flight login
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace

int run_mirror_window(BaseBridge& base, DiagnosticsReporter* reporter,
                      DiagnosticsPrefs* prefs,
                      const std::string& probe_summary,
                      const std::string& base_summary) {
    g_probe_summary = probe_summary;
    g_base_summary = base_summary;
    g_reporter = reporter;
    g_prefs = prefs;
    g_report_dir = default_report_dir();
    LoginController login(base);
    g_login = &login;
    g_base = &base;
    // Per-grid persisted ToS acceptance + the session-only
    // critical-message record. The file lives beside the
    // diagnostics dir in the per-user app-data dir.
    TosAcceptance tos(TosAcceptance::default_tos_accepted_path());
    g_tos_acceptance = &tos;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"LinkpointOculusMirror";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName,
                                L"Linkpoint Oculus — Mirror",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, 540, 390, nullptr, nullptr,
                                wc.hInstance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_tos_acceptance = nullptr;
    g_login = nullptr;
    g_base = nullptr;
    return static_cast<int>(msg.wParam);
}

}  // namespace lpoculus

#endif  // _WIN32
