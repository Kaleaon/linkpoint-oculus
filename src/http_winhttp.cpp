// http_winhttp.cpp — the Windows HTTP leg for diagnostics.
//
// POSTs a report body to an https URL with WinHTTP and returns true
// only on a 2xx status. Plain WinHTTP boilerplate: open a session,
// connect, open a POST request, send the body, read the status.
//
// UNVERIFIED-ON-WINDOWS: written against the WinHTTP documentation
// on a Linux VM; it has never been compiled with MSVC or run on
// Windows. Only https URLs are accepted (the ingest endpoint is
// https); anything else fails honestly instead of downgrading.
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>

#include <memory>
#include <string>

#include "linkpoint_oculus/diagnostics.h"

namespace lpoculus {
namespace {

std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(),
                                      static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                        out.data(), n);
    return out;
}

// Splits "https://host[:port]/path..." into host, port, path.
// Returns false for anything that is not an https URL.
bool split_https_url(const std::string& url, std::string* host, int* port,
                     std::string* path) {
    const std::string prefix = "https://";
    if (url.compare(0, prefix.size(), prefix) != 0) return false;
    const std::size_t host_start = prefix.size();
    std::size_t slash = url.find('/', host_start);
    const std::string hostport =
        url.substr(host_start, slash == std::string::npos
                                    ? std::string::npos
                                    : slash - host_start);
    *path = slash == std::string::npos ? "/" : url.substr(slash);
    *port = INTERNET_DEFAULT_HTTPS_PORT;
    const std::size_t colon = hostport.find(':');
    if (colon != std::string::npos) {
        *host = hostport.substr(0, colon);
        try {
            *port = std::stoi(hostport.substr(colon + 1));
        } catch (...) {
            return false;
        }
    } else {
        *host = hostport;
    }
    return !host->empty() && *port > 0 && *port <= 65535;
}

struct HandleCloser {
    void operator()(HINTERNET h) const {
        if (h) WinHttpCloseHandle(h);
    }
};

}  // namespace

bool winhttp_post(const std::string& url, const std::string& body) {
    std::string host, path;
    int port = 0;
    if (!split_https_url(url, &host, &port, &path)) return false;

    std::unique_ptr<void, HandleCloser> session(
        WinHttpOpen(L"Linkpoint-Oculus/0.1.0",
                    WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) return false;
    std::unique_ptr<void, HandleCloser> connection(WinHttpConnect(
        session.get(), widen(host).c_str(), static_cast<INTERNET_PORT>(port),
        0));
    if (!connection) return false;
    std::unique_ptr<void, HandleCloser> request(
        WinHttpOpenRequest(connection.get(), L"POST", widen(path).c_str(),
                           nullptr, WINHTTP_NO_REFERER,
                           WINHTTP_DEFAULT_ACCEPT_TYPES,
                           WINHTTP_FLAG_SECURE));
    if (!request) return false;
    const std::wstring headers =
        L"Content-Type: application/json\r\nUser-Agent: Linkpoint-Oculus/0.1.0";
    if (!WinHttpSendRequest(request.get(), headers.c_str(),
                            static_cast<DWORD>(headers.size()),
                            const_cast<char*>(body.data()),
                            static_cast<DWORD>(body.size()),
                            static_cast<DWORD>(body.size()), 0)) {
        return false;
    }
    if (!WinHttpReceiveResponse(request.get(), nullptr)) return false;
    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(),
                             WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status,
                             &status_size, WINHTTP_NO_HEADER_INDEX)) {
        return false;
    }
    return status >= 200 && status < 300;
}

}  // namespace lpoculus

#endif  // _WIN32
