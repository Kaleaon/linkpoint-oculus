// base_bridge.h — dynamic bridge to the linkpoint-base native library.
//
// The shared core compiles to a native Windows DLL (mingwX64) with a
// C ABI (linkpoint_base.h, ABI "0.1.0"). The shell loads it at
// runtime (LoadLibrary on Windows, dlopen in the Linux harness) and
// resolves only the symbols M1 needs: version, login, logout, and
// login-failure description. If the DLL is absent, every call
// reports kNotLinked — the shell shows that honestly instead of
// pretending a login happened (the family stub rule).
//
// The structs below copy the ABI definitions verbatim from
// linkpoint_base.h (LpLoginRequest / LpLoginResult /
// LpLoginFailure). They must never drift from that header; the
// harness static-checks sizes of the fixed buffers it relies on.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace lpoculus {

inline constexpr const char* kGridAgni = "agni";      // Second Life
inline constexpr const char* kGridAditi = "aditi";    // SL Beta
inline constexpr const char* kGridOsgrid = "osgrid";  // OSgrid
inline constexpr const char* kGridKitely = "kitely";  // Kitely
inline constexpr const char* kGridLocal = "local";    // Local OpenSim :9000

struct LpLoginRequest {
    const char* grid_key;
    const char* grid_login_url;  // NULL = built-in URL for grid_key
    const char* username;        // "First Last", "first.last", or one name
    const char* password;        // plaintext; hashed inside the base
    const char* start;           // "last", "home", or "uri:Region&x&y&z"
    const char* mfa_token;       // "" when none
    const char* mfa_hash;        // "" when none
    const char* device_id;       // per-install id; hashed, never sent raw
    const char* platform;        // "Windows" on this shell
    const char* platform_version;
    const char* viewer_version;  // real stamped build version; NULL/"" = base fallback
    int32_t tos_accepted;        // 1 ONLY when the user accepted this grid's ToS in-app
    int32_t critical_read;       // 1 ONLY after the grid's critical message was shown
};

struct LpLoginResult {
    char agent_id[64];
    char session_id[64];
    char secure_session_id[64];
    int32_t circuit_code;
    char sim_ip[64];
    int32_t sim_port;
    char seed_capability[512];
    char first_name[128];
    char last_name[128];
    int32_t region_x;
    int32_t region_y;
    char message[512];
    char mfa_hash[256];
    int32_t first_login;
    char inventory_root_id[64];
};

struct LpLoginFailure {
    char reason[64];
    char code[32];
    int32_t mfa_required;
    char message[512];
    char grid_message[512];
};

class BaseBridge {
public:
    enum class Status : int32_t { kOk = 0, kNotLinked = 1, kFailed = 2 };

    BaseBridge() = default;
    ~BaseBridge();
    BaseBridge(const BaseBridge&) = delete;
    BaseBridge& operator=(const BaseBridge&) = delete;

    // Loads linkpoint_base.dll (Windows) / liblinkpoint_base.so
    // (harness) from `path`, or the default search path when empty.
    // Returns false and sets last_error() when the library or a
    // required symbol is missing — nothing is faked.
    bool load(const std::string& path);
    bool loaded() const { return handle_ != nullptr; }
    const std::string& last_error() const { return last_error_; }

    std::string base_version() const;  // "" when not linked

    // Blocking login — call from a worker thread, never the frame
    // loop or the UI thread. kNotLinked when the DLL is absent.
    Status login(const LpLoginRequest& request, LpLoginResult* out,
                 std::string* error, std::string* error_code);
    void logout();  // safe no-op when not linked / no session

private:
    using LoginFn = int (*)(const LpLoginRequest*, LpLoginResult*, char*, std::size_t,
                            char*, std::size_t);
    using LogoutFn = void (*)();
    using VersionFn = const char* (*)();

    void* handle_ = nullptr;
    LoginFn login_fn_ = nullptr;
    LogoutFn logout_fn_ = nullptr;
    VersionFn version_fn_ = nullptr;
    std::string last_error_;
};

}  // namespace lpoculus
