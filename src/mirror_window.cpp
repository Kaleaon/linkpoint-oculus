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
#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/mirror_window.h"

namespace lpoculus {
namespace {

constexpr int kIdUsername = 101;
constexpr int kIdPassword = 102;
constexpr int kIdGrid = 103;
constexpr int kIdLogin = 104;
constexpr int kIdProbe = 105;
constexpr int kIdReport = 106;
constexpr int kIdAutoSend = 107;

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
LoginController* g_login = nullptr;  // owned by run_mirror_window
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
    static const char* kGridKeys[] = {kGridAgni, kGridAditi, kGridOsgrid,
                                      kGridKitely, kGridLocal};
    const LRESULT sel = SendMessageW(g_grid, CB_GETCURSEL, 0, 0);
    const char* grid_key =
        (sel >= 0 && sel < static_cast<LRESULT>(std::size(kGridKeys)))
            ? kGridKeys[sel]
            : kGridAgni;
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
    // 0 until the user accepts this grid's ToS / reads its critical
    // message in-app — the controller never sets these itself, and
    // the base reports the refusal honestly if it needs them.
    req.tos_accepted = 0;
    req.critical_read = 0;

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
                                     WS_BORDER | ES_AUTOHIDESEL, 100, 46,
                                     260, 22, kIdUsername);
            add_control(hwnd, L"STATIC", L"Password:", 0, 76, 80, 20, 0);
            g_password = add_control(hwnd, L"EDIT", L"",
                                     WS_BORDER | ES_PASSWORD, 100, 74,
                                     260, 22, kIdPassword);
            add_control(hwnd, L"STATIC", L"Grid:", 0, 104, 80, 20, 0);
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
            g_auto_send = add_control(hwnd, L"BUTTON",
                                      L"Send bug reports automatically",
                                      BS_AUTOCHECKBOX, 16, 212, 260, 20,
                                      kIdAutoSend);
            // Default ON (Joe's order); in-memory for M1 — persisting
            // the toggle across runs is a follow-up, see
            // docs/M1-DIAGNOSTICS.md.
            SendMessageW(g_auto_send, BM_SETCHECK, BST_CHECKED, 0);
            g_status = add_control(hwnd, L"STATIC",
                                   widen(g_probe_summary + "\n" + g_base_summary)
                                       .c_str(),
                                   0, 16, 240, 496, 60, 0);
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wparam) == kIdLogin) {
                on_login_clicked();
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
                      const std::string& probe_summary,
                      const std::string& base_summary) {
    g_probe_summary = probe_summary;
    g_base_summary = base_summary;
    g_reporter = reporter;
    g_report_dir = default_report_dir();
    LoginController login(base);
    g_login = &login;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"LinkpointOculusMirror";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName,
                                L"Linkpoint Oculus — Mirror",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, 540, 340, nullptr, nullptr,
                                wc.hInstance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_login = nullptr;
    return static_cast<int>(msg.wParam);
}

}  // namespace lpoculus

#endif  // _WIN32
