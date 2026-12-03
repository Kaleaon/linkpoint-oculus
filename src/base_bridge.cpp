#include "linkpoint_oculus/base_bridge.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace lpoculus {
namespace {

void* open_library(const std::string& path, std::string* error) {
#if defined(_WIN32)
    const std::wstring wpath(path.begin(), path.end());
    HMODULE h = path.empty() ? LoadLibraryW(L"linkpoint_base.dll")
                             : LoadLibraryW(wpath.c_str());
    if (!h && error) *error = "LoadLibrary(linkpoint_base.dll) failed";
    return static_cast<void*>(h);
#else
    void* h = dlopen(path.empty() ? "liblinkpoint_base.so" : path.c_str(),
                     RTLD_NOW | RTLD_LOCAL);
    if (!h && error) {
        const char* dl = dlerror();  // call once — a second call returns NULL
        *error = dl ? dl : "dlopen failed";
    }
    return h;
#endif
}

void* resolve(void* handle, const char* name) {
#if defined(_WIN32)
    return reinterpret_cast<void*>(
        GetProcAddress(static_cast<HMODULE>(handle), name));
#else
    return dlsym(handle, name);
#endif
}

void close_library(void* handle) {
#if defined(_WIN32)
    if (handle) FreeLibrary(static_cast<HMODULE>(handle));
#else
    if (handle) dlclose(handle);
#endif
}

}  // namespace

BaseBridge::~BaseBridge() { close_library(handle_); }

bool BaseBridge::load(const std::string& path) {
    handle_ = open_library(path, &last_error_);
    if (!handle_) return false;
    login_fn_ = reinterpret_cast<LoginFn>(resolve(handle_, "lp_login"));
    logout_fn_ = reinterpret_cast<LogoutFn>(resolve(handle_, "lp_logout"));
    version_fn_ = reinterpret_cast<VersionFn>(resolve(handle_, "lp_base_version"));
    if (!login_fn_ || !logout_fn_ || !version_fn_) {
        last_error_ = "linkpoint-base library is missing a required lp_* symbol";
        close_library(handle_);
        handle_ = nullptr;
        login_fn_ = nullptr;
        logout_fn_ = nullptr;
        version_fn_ = nullptr;
        return false;
    }
    return true;
}

std::string BaseBridge::base_version() const {
    if (!loaded() || !version_fn_) return "";
    const char* v = version_fn_();
    return v ? v : "";
}

BaseBridge::Status BaseBridge::login(const LpLoginRequest& request,
                                     LpLoginResult* out, std::string* error,
                                     std::string* error_code) {
    if (!loaded() || !login_fn_) return Status::kNotLinked;
    char err_buf[1024] = {0};
    char code_buf[128] = {0};
    const int rc = login_fn_(&request, out, err_buf, sizeof(err_buf), code_buf,
                             sizeof(code_buf));
    if (error) *error = err_buf;
    if (error_code) *error_code = code_buf;
    return rc == 0 ? Status::kOk : Status::kFailed;
}

void BaseBridge::logout() {
    if (loaded() && logout_fn_) logout_fn_();
}

}  // namespace lpoculus
