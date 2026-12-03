// mirror_window.cpp — plain Win32 mirror window (M1 skeleton).
// UNVERIFIED-ON-WINDOWS: written against the Win32 documentation on
// a Linux VM; it has not been compiled with MSVC yet.
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "linkpoint_oculus/mirror_window.h"

namespace lpoculus {
namespace {

constexpr int kIdUsername = 101;
constexpr int kIdPassword = 102;
constexpr int kIdGrid = 103;
constexpr int kIdLogin = 104;
constexpr int kIdProbe = 105;

std::string g_probe_summary;
std::string g_base_summary;
HWND g_status = nullptr;

std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(),
                                      static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                        out.data(), n);
    return out;
}

void set_status(const std::string& text) {
    if (g_status) SetWindowTextW(g_status, widen(text).c_str());
}

HWND add_control(HWND parent, const wchar_t* cls, const wchar_t* text,
                 DWORD style, int x, int y, int w, int h, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w,
                           h, parent, reinterpret_cast<HMENU>(
                                          static_cast<INT_PTR>(id)),
                           GetModuleHandleW(nullptr), nullptr);
}

LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
        case WM_CREATE: {
            add_control(hwnd, L"STATIC", L"Linkpoint — Oculus Rift viewer (M1)",
                        0, 16, 12, 460, 20, 0);
            add_control(hwnd, L"STATIC", L"Username:", 0, 16, 48, 80, 20, 0);
            add_control(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHIDESEL, 100, 46,
                        260, 22, kIdUsername);
            add_control(hwnd, L"STATIC", L"Password:", 0, 76, 80, 20, 0);
            add_control(hwnd, L"EDIT", L"", WS_BORDER | ES_PASSWORD, 100, 74,
                        260, 22, kIdPassword);
            add_control(hwnd, L"STATIC", L"Grid:", 0, 104, 80, 20, 0);
            HWND grid = add_control(hwnd, L"COMBOBOX", L"",
                                    CBS_DROPDOWNLIST | WS_VSCROLL, 100, 102, 260,
                                    120, kIdGrid);
            const wchar_t* grids[] = {L"Second Life (agni)", L"SL Beta (aditi)",
                                      L"OSgrid", L"Kitely", L"Local OpenSim"};
            for (const wchar_t* g : grids)
                SendMessageW(grid, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g));
            SendMessageW(grid, CB_SETCURSEL, 0, 0);
            add_control(hwnd, L"BUTTON", L"Log in (via linkpoint-base)", 0, 100,
                        134, 260, 28, kIdLogin);
            add_control(hwnd, L"BUTTON", L"Re-check headset", 0, 372, 134, 140,
                        28, kIdProbe);
            g_status = add_control(hwnd, L"STATIC",
                                   widen(g_probe_summary + "\n" + g_base_summary)
                                       .c_str(),
                                   0, 16, 176, 496, 60, 0);
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wparam) == kIdLogin) {
                // M1: the login call shape is proven by the harness
                // (tools/probe_harness.cpp) against BaseBridge; the
                // worker-thread wiring lands with the base DLL.
                set_status("Login wiring: linkpoint-base DLL not linked in "
                           "this build — see docs/M1-SKELETON.md");
                return 0;
            }
            if (LOWORD(wparam) == kIdProbe) {
                set_status(g_probe_summary + "\n" + g_base_summary);
                return 0;
            }
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace

int run_mirror_window(const std::string& probe_summary,
                      const std::string& base_summary) {
    g_probe_summary = probe_summary;
    g_base_summary = base_summary;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"LinkpointOculusMirror";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName,
                                L"Linkpoint Oculus — Mirror",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, 540, 300, nullptr, nullptr,
                                wc.hInstance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

}  // namespace lpoculus

#endif  // _WIN32
