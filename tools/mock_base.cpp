// mock_base.cpp — a fake linkpoint-base library for the harness.
//
// Built as libmock_base.so (Linux harness only, never shipped) and
// loaded through BaseBridge::load, so the login controller can be
// exercised end-to-end without a real DLL, a grid, or a network.
// Behaviour is driven entirely by the request, so the harness can
// cover success, failure, and slow-login cancellation:
//
//   username "slow-user"  -> sleeps 300 ms, then succeeds
//   password "wrong-password" -> fails, error "Invalid username or
//     password", code "auth"
//   anything else         -> succeeds immediately
//
// The success result is a fixed plausible shape (local OpenSim
// 127.0.0.1:9000); it is test data, not a real login.
#include <chrono>
#include <cstring>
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
            std::strncpy(error, "Invalid username or password",
                         error_size - 1);
            error[error_size - 1] = '\0';
        }
        if (code && code_size > 0) {
            std::strncpy(code, "auth", code_size - 1);
            code[code_size - 1] = '\0';
        }
        return 1;
    }
    fill_success(out);
    return 0;
}

}  // extern "C"
