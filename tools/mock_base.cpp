// mock_base.cpp — a fake linkpoint-base library for the harness.
//
// Built as libmock_base.so / mock_base.dll (harness only, never
// shipped; CMake sets WINDOWS_EXPORT_ALL_SYMBOLS so the plain
// extern "C" lp_* symbols are exported from the Windows DLL) and
// loaded through BaseBridge::load, so the login controller can be
// exercised end-to-end without a real DLL, a grid, or a network.
// Behaviour is driven entirely by the request, so the harness can
// cover success, failure, and slow-login cancellation:
//
//   username "slow-user"  -> sleeps 300 ms, then succeeds
//   password "wrong-password" -> fails, error "Invalid username or
//     password", code "auth"
//   anything else         -> sleeps 50 ms, then succeeds
//
// The 50 ms on the fast success path is deliberate, not slowness
// for its own sake: a real lp_login is a network round-trip and
// never returns in microseconds, and the harness checks that the
// controller reports kRunning right after start(). With an instant
// mock the worker could finish (state kSucceeded) before the main
// thread read the state — the Dec 3 flake, reproduced 3x under
// load. 50 ms is far above thread-start jitter and negligible test
// time; the slow path stays 300 ms and the failure path instant
// (no test reads kRunning after a failing start).
//
// The success result is a fixed plausible shape (local OpenSim
// 127.0.0.1:9000); it is test data, not a real login.
//
// M19.33: the mock also exports the optional pure surfaces
// (lp_login_describe_failure / lp_grid_terms_url /
// lp_login_effective_version) implementing the linkpoint_base.h
// contract verbatim, so the bridge's optional-symbol path is
// exercised end-to-end. It is a contract double, not the base.
#include <chrono>
#include <cstring>
#include <string>
#include <thread>

#include "linkpoint_oculus/base_bridge.h"

namespace {

void fill_success(lpoculus::LpLoginResult* out) {
    std::memset(out, 0, sizeof(*out));
    std::strncpy(out->agent_id, "00000000-0000-0000-0000-000000000001",
                 sizeof(out->agent_id) - 1);
    std::strncpy(out->session_id, "mock-session", sizeof(out->session_id) - 1);
    std::strncpy(out->secure_session_id, "mock-secure",
                 sizeof(out->secure_session_id) - 1);
    out->circuit_code = 1234;
    std::strncpy(out->sim_ip, "127.0.0.1", sizeof(out->sim_ip) - 1);
    out->sim_port = 9000;
    std::strncpy(out->seed_capability, "http://127.0.0.1:9000/CAPS/mock",
                 sizeof(out->seed_capability) - 1);
    std::strncpy(out->first_name, "Test", sizeof(out->first_name) - 1);
    std::strncpy(out->last_name, "User", sizeof(out->last_name) - 1);
    out->region_x = 1000;
    out->region_y = 1000;
    std::strncpy(out->message, "mock login ok", sizeof(out->message) - 1);
    std::strncpy(out->inventory_root_id,
                 "00000000-0000-0000-0000-000000000002",
                 sizeof(out->inventory_root_id) - 1);
}

}  // namespace

extern "C" {

const char* lp_base_version() { return "0.1.0-mock"; }

void lp_logout() {}

int lp_login(const lpoculus::LpLoginRequest* req, lpoculus::LpLoginResult* out,
             char* error, std::size_t error_size, char* code,
             std::size_t code_size) {
    if (!req || !out) return 1;
    if (req->username && std::strcmp(req->username, "slow-user") == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        fill_success(out);
        return 0;
    }
    if (req->password && std::strcmp(req->password, "wrong-password") == 0) {
        if (error && error_size > 0) {
            // Per linkpoint_base.h, lp_login's error/error_code are
            // the DESCRIBED failure (key -> bad_credentials), not
            // the raw grid reason.
            std::strncpy(error, "The name or password is incorrect.",
                         error_size - 1);
            error[error_size - 1] = '\0';
        }
        if (code && code_size > 0) {
            std::strncpy(code, "bad_credentials", code_size - 1);
            code[code_size - 1] = '\0';
        }
        return 1;
    }
    // Fast success: 50 ms, so the harness can observe kRunning
    // after start() (see the header comment — an instant mock
    // flaked the "login state is running" check).
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    fill_success(out);
    return 0;
}

const char* lp_grid_terms_url(const char* grid_key) {
    if (grid_key && (std::strcmp(grid_key, "agni") == 0 ||
                     std::strcmp(grid_key, "aditi") == 0)) {
        return "https://lindenlab.com/legal/second-life-terms-and-conditions";
    }
    return "";
}

int lp_login_effective_version(const char* viewer_version, char* out,
                               std::size_t out_len) {
    if (!out || out_len == 0) return 1;
    std::string v = viewer_version ? viewer_version : "";
    const std::size_t first = v.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        v = "2.0.0";  // LP_VIEWER_IDENTITY_FALLBACK_VERSION
    } else {
        const std::size_t last = v.find_last_not_of(" \t\r\n");
        v = v.substr(first, last - first + 1);
        if (v.size() > 32) v.resize(32);
    }
    std::strncpy(out, v.c_str(), out_len - 1);
    out[out_len - 1] = '\0';
    return 0;
}

int lp_login_describe_failure(const char* reason, const char* grid_message,
                              lpoculus::LpLoginFailure* out) {
    if (!out) return 1;
    std::memset(out, 0, sizeof(*out));
    const std::string r = reason ? reason : "";
    const std::string grid = grid_message ? grid_message : "";
    struct Known { const char* reason; const char* code; const char* message; };
    static const Known kKnown[] = {
        {"mfa_challenge", "mfa_required",
         "This account uses multi-factor authentication. Enter the "
         "code from your authenticator app."},
        {"key", "bad_credentials", "The name or password is incorrect."},
        {"presence", "already_logged_in",
         "This account is already logged in. Wait a minute and try "
         "again, or log out of the other session."},
        {"tos", "terms",
         "The grid requires you to accept its Terms of Service "
         "before logging in."},
        {"update", "update_required",
         "The grid requires a newer viewer version."},
        {"critical", "critical_message",
         "The grid has a critical message that must be read before "
         "logging in:"},
        {"disabled", "account_disabled",
         "This account has been disabled."},
        {"mfa_failure", "mfa_failed",
         "The multi-factor code was not accepted. Try the next code."},
    };
    const Known* known = nullptr;
    for (const Known& k : kKnown) {
        if (r == k.reason) known = &k;
    }
    std::string message;
    const char* code = "login_failed";
    if (known) {
        code = known->code;
        message = known->message;
        if (r == "critical" && !grid.empty() &&
            grid.find_first_not_of(" \t\r\n") != std::string::npos) {
            message += " " + grid;
        }
    } else {
        message = grid.empty() ? "Login failed" : grid;
    }
    std::strncpy(out->reason, r.c_str(), sizeof(out->reason) - 1);
    std::strncpy(out->code, code, sizeof(out->code) - 1);
    out->mfa_required =
        (r == "mfa_challenge" || r == "mfa_failure") ? 1 : 0;
    std::strncpy(out->message, message.c_str(), sizeof(out->message) - 1);
    std::strncpy(out->grid_message, grid.c_str(),
                 sizeof(out->grid_message) - 1);
    return 0;
}

}  // extern "C"
