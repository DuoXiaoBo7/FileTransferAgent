// FileTransferAgent - native ISO C++23 HTTP file upload console service.
// Only the C++ standard library and the header-only cpp-httplib are used.
// No Qt headers, modules, libraries, or Qt-specific APIs are referenced.

#include "httplib.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <userenv.h>
#include <wtsapi32.h>
#endif

namespace fs = std::filesystem;

namespace {

constexpr int kDefaultPort = 8888;
constexpr std::size_t kMaxPayloadBytes = 512ull * 1024 * 1024;
constexpr std::size_t kMaxSingleFileBytes = 100ull * 1024 * 1024;
constexpr std::size_t kMaxFilesPerRequest = 20;

constexpr std::string_view kSubjects[] = {
    "语文", "数学", "英语", "物理", "化学", "政治", "历史", "地理", "生物"
};

bool is_valid_subject(std::string_view subject) {
    return std::find(std::begin(kSubjects), std::end(kSubjects), subject) != std::end(kSubjects);
}

fs::path resolve_desktop_dir() {
#ifdef _WIN32
    // When running as LocalSystem service, SHGetKnownFolderPath would return
    // systemprofile\Desktop. Resolve the active console user's profile instead.
    const DWORD session = WTSGetActiveConsoleSessionId();
    HANDLE user_token = nullptr;
    if (session != 0xFFFFFFFF && WTSQueryUserToken(session, &user_token)) {
        DWORD size = 0;
        GetUserProfileDirectoryW(user_token, nullptr, &size);
        if (size > 0) {
            std::wstring profile(size, L'\0');
            if (GetUserProfileDirectoryW(user_token, profile.data(), &size)) {
                CloseHandle(user_token);
                return fs::path(profile) / L"Desktop";
            }
        }
        CloseHandle(user_token);
    }
    PWSTR wide_path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &wide_path)) &&
        wide_path != nullptr) {
        fs::path result(wide_path);
        CoTaskMemFree(wide_path);
        return result;
    }
    if (const char* home = std::getenv("USERPROFILE")) {
        return fs::path(home) / "Desktop";
    }
#else
    if (const char* home = std::getenv("HOME")) {
        return fs::path(home) / "Desktop";
    }
#endif
    return fs::current_path() / "Desktop";
}

httplib::Server* g_server = nullptr;

void handle_signal(int /*sig*/) {
    if (g_server != nullptr) {
        g_server->stop();
    }
}

#ifdef _WIN32
SERVICE_STATUS_HANDLE g_service_status_handle = nullptr;
SERVICE_STATUS g_service_status{};

void report_service_status(DWORD state, DWORD win32_exit_code = NO_ERROR,
                           DWORD wait_hint = 0) {
    if (g_service_status_handle == nullptr) return;
    g_service_status.dwCurrentState = state;
    g_service_status.dwWin32ExitCode = win32_exit_code;
    g_service_status.dwWaitHint = wait_hint;
    g_service_status.dwCheckPoint = (state == SERVICE_START_PENDING ||
                                     state == SERVICE_STOP_PENDING) ? 1 : 0;
    SetServiceStatus(g_service_status_handle, &g_service_status);
}

void WINAPI service_ctrl_handler(DWORD control) {
    if (control == SERVICE_CONTROL_STOP || control == SERVICE_CONTROL_SHUTDOWN) {
        report_service_status(SERVICE_STOP_PENDING, NO_ERROR, 5000);
        if (g_server != nullptr) g_server->stop();
    } else {
        report_service_status(g_service_status.dwCurrentState);
    }
}

constexpr const wchar_t* kServiceName = L"FileTransferAgent";
constexpr const wchar_t* kServiceDisplayName = L"FileTransferAgent HTTP Service";

std::wstring module_path_w() {
    std::vector<wchar_t> buf(1024);
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(),
                                       static_cast<DWORD>(buf.size()));
    if (n == 0 || n >= buf.size()) return {};
    return std::wstring(buf.data(), n);
}

DWORD service_state(DWORD& err) {
    err = NO_ERROR;
    SC_HANDLE mgr = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (mgr == nullptr) {
        err = GetLastError();
        return 0;
    }
    SC_HANDLE svc = OpenServiceW(mgr, kServiceName, SERVICE_QUERY_STATUS);
    if (svc == nullptr) {
        err = GetLastError();
        CloseServiceHandle(mgr);
        return 0;
    }
    SERVICE_STATUS st{};
    const bool ok = QueryServiceStatus(svc, &st) != FALSE;
    if (!ok) err = GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(mgr);
    return ok ? st.dwCurrentState : 0;
}

bool wait_for_service_state(DWORD target, int timeout_ms = 15000) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        DWORD err = 0;
        const DWORD st = service_state(err);
        if (st == target) return true;
        if (st == SERVICE_STOPPED && target == SERVICE_STOPPED) return true;
        if (st == 0 && err != ERROR_SERVICE_DOES_NOT_EXIST &&
            target != SERVICE_STOPPED) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    return false;
}

int service_install() {
    const std::wstring exe = module_path_w();
    if (exe.empty()) {
        std::cerr << "Failed to resolve executable path.\n";
        return 1;
    }
    const std::wstring bin_path = L"\"" + exe + L"\"";
    SC_HANDLE mgr = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CREATE_SERVICE);
    if (mgr == nullptr) {
        std::cerr << "OpenSCManagerW failed: " << GetLastError()
                  << " (administrator privileges required)\n";
        return 1;
    }
    SC_HANDLE svc = CreateServiceW(
        mgr, kServiceName, kServiceDisplayName, SERVICE_ALL_ACCESS,
        SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL,
        bin_path.c_str(), nullptr, nullptr, nullptr, nullptr, nullptr);
    if (svc == nullptr && GetLastError() == ERROR_SERVICE_EXISTS) {
        svc = OpenServiceW(mgr, kServiceName,
                           SERVICE_CHANGE_CONFIG | SERVICE_START);
        if (svc != nullptr) {
            ChangeServiceConfigW(
                svc, SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START,
                SERVICE_ERROR_NORMAL, bin_path.c_str(), nullptr, nullptr,
                nullptr, nullptr, nullptr, kServiceDisplayName);
        }
    }
    const bool ok = svc != nullptr;
    const DWORD err = ok ? NO_ERROR : GetLastError();
    if (svc != nullptr) CloseServiceHandle(svc);
    CloseServiceHandle(mgr);
    if (ok) {
        std::cout << "Service installed (auto start): FileTransferAgent\n";
        return 0;
    }
    std::cerr << "CreateServiceW failed: " << err << '\n';
    return 1;
}

int service_uninstall() {
    SC_HANDLE mgr = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (mgr == nullptr) {
        std::cerr << "OpenSCManagerW failed: " << GetLastError() << '\n';
        return 1;
    }
    SC_HANDLE svc = OpenServiceW(
        mgr, kServiceName, SERVICE_STOP | DELETE | SERVICE_QUERY_STATUS);
    if (svc == nullptr) {
        const DWORD err = GetLastError();
        CloseServiceHandle(mgr);
        if (err == ERROR_SERVICE_DOES_NOT_EXIST) {
            std::cout << "Service not installed.\n";
            return 0;
        }
        std::cerr << "OpenServiceW failed: " << err << '\n';
        return 1;
    }
    SERVICE_STATUS st{};
    if (ControlService(svc, SERVICE_CONTROL_STOP, &st) ||
        GetLastError() == ERROR_SERVICE_NOT_ACTIVE) {
        wait_for_service_state(SERVICE_STOPPED, 10000);
    }
    const bool ok = DeleteService(svc) != FALSE;
    const DWORD err = ok ? NO_ERROR : GetLastError();
    CloseServiceHandle(svc);
    CloseServiceHandle(mgr);
    if (ok) {
        std::cout << "Service uninstalled: FileTransferAgent\n";
        return 0;
    }
    std::cerr << "DeleteService failed: " << err << '\n';
    return 1;
}

int service_start() {
    SC_HANDLE mgr = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (mgr == nullptr) {
        std::cerr << "OpenSCManagerW failed: " << GetLastError() << '\n';
        return 1;
    }
    SC_HANDLE svc = OpenServiceW(mgr, kServiceName, SERVICE_START);
    if (svc == nullptr) {
        const DWORD err = GetLastError();
        CloseServiceHandle(mgr);
        std::cerr << "OpenServiceW failed: " << err << '\n';
        return 1;
    }
    bool ok = StartServiceW(svc, 0, nullptr) != FALSE ||
              GetLastError() == ERROR_SERVICE_ALREADY_RUNNING;
    if (ok) ok = wait_for_service_state(SERVICE_RUNNING, 15000);
    CloseServiceHandle(svc);
    CloseServiceHandle(mgr);
    std::cout << (ok ? "Service started: FileTransferAgent\n"
                     : "Failed to start service.\n");
    return ok ? 0 : 1;
}

int service_stop() {
    SC_HANDLE mgr = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (mgr == nullptr) {
        std::cerr << "OpenSCManagerW failed: " << GetLastError() << '\n';
        return 1;
    }
    SC_HANDLE svc = OpenServiceW(mgr, kServiceName, SERVICE_STOP);
    if (svc == nullptr) {
        const DWORD err = GetLastError();
        CloseServiceHandle(mgr);
        if (err == ERROR_SERVICE_DOES_NOT_EXIST) {
            std::cout << "Service not installed.\n";
            return 0;
        }
        std::cerr << "OpenServiceW failed: " << err << '\n';
        return 1;
    }
    SERVICE_STATUS st{};
    bool ok = ControlService(svc, SERVICE_CONTROL_STOP, &st) != FALSE ||
              GetLastError() == ERROR_SERVICE_NOT_ACTIVE;
    if (ok) ok = wait_for_service_state(SERVICE_STOPPED, 15000);
    CloseServiceHandle(svc);
    CloseServiceHandle(mgr);
    std::cout << (ok ? "Service stopped: FileTransferAgent\n"
                     : "Failed to stop service.\n");
    return ok ? 0 : 1;
}

int service_status() {
    DWORD err = 0;
    const DWORD st = service_state(err);
    if (st == 0) {
        if (err == ERROR_SERVICE_DOES_NOT_EXIST) {
            std::cout << "Service: not installed\n";
            return 0;
        }
        std::cerr << "QueryServiceStatus failed: " << err << '\n';
        return 1;
    }
    const char* label = "UNKNOWN";
    switch (st) {
        case SERVICE_STOPPED: label = "STOPPED"; break;
        case SERVICE_START_PENDING: label = "START_PENDING"; break;
        case SERVICE_STOP_PENDING: label = "STOP_PENDING"; break;
        case SERVICE_RUNNING: label = "RUNNING"; break;
        case SERVICE_PAUSED: label = "PAUSED"; break;
        default: break;
    }
    std::cout << "Service: " << label << '\n';
    return 0;
}
#endif

std::string timestamp() {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &now);
#else
    localtime_r(&now, &local_tm);
#endif
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &local_tm);
    return buffer;
}

std::mutex g_log_mutex;
std::ofstream g_log_file;

fs::path resolve_log_file(const fs::path& base_dir) {
    std::error_code ec;
    const fs::path log_dir = base_dir / "logs";
    fs::create_directories(log_dir, ec);
    if (ec) return {};
    const fs::path log_file = log_dir / "FileTransferAgent.log";
    // Keep a single 5 MiB rotation so long-running services do not fill the disk.
    constexpr std::uintmax_t kMaxLogBytes = 5ull * 1024 * 1024;
    const auto size = fs::file_size(log_file, ec);
    if (!ec && size > kMaxLogBytes) {
        const fs::path old_file = log_dir / "FileTransferAgent.old.log";
        fs::remove(old_file, ec);
        std::error_code rename_ec;
        fs::rename(log_file, old_file, rename_ec);
    }
    return log_file;
}

void init_file_logging(const fs::path& base_dir) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_file.is_open()) return;
    const fs::path log_file = resolve_log_file(base_dir);
    if (log_file.empty()) return;
    g_log_file.open(log_file, std::ios::out | std::ios::app | std::ios::binary);
}

void log_line(std::string_view message) {
    const std::string line = "[" + timestamp() + "] " + std::string(message) + "\n";
    std::lock_guard<std::mutex> lock(g_log_mutex);
    std::cout << line << std::flush;
    if (g_log_file.is_open()) {
        g_log_file << line << std::flush;
    }
}

std::string json_escape(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 2);
    for (unsigned char c : input) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
                break;
        }
    }
    return out;
}

std::string json_string(std::string_view input) {
    return '"' + json_escape(input) + '"';
}

void send_json(httplib::Response& res, int status, const std::string& body) {
    res.status = status;
    res.set_header("Content-Type", "application/json; charset=utf-8");
    res.set_header("Cache-Control", "no-store");
    res.set_header("X-Content-Type-Options", "nosniff");
    res.set_content(body, "application/json; charset=utf-8");
}

std::string mime_type(const fs::path& path) {
    static const std::unordered_map<std::string, std::string> kTypes = {
        {".html", "text/html; charset=utf-8"},
        {".htm",  "text/html; charset=utf-8"},
        {".css",  "text/css; charset=utf-8"},
        {".js",   "text/javascript; charset=utf-8"},
        {".mjs",  "text/javascript; charset=utf-8"},
        {".json", "application/json; charset=utf-8"},
        {".txt",  "text/plain; charset=utf-8"},
        {".svg",  "image/svg+xml"},
        {".png",  "image/png"},
        {".jpg",  "image/jpeg"},
        {".jpeg", "image/jpeg"},
        {".gif",  "image/gif"},
        {".ico",  "image/x-icon"},
        {".webp", "image/webp"},
        {".woff2", "font/woff2"},
        {".pdf",  "application/pdf"},
    };
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto it = kTypes.find(ext);
    return it != kTypes.end() ? it->second : "application/octet-stream";
}

// Remove directory components, illegal Windows filename characters, and control
// characters while preserving UTF-8 sequences.
std::string sanitize_filename(std::string_view raw) {
    const std::size_t slash = raw.find_last_of("/\\");
    if (slash != std::string_view::npos) {
        raw = raw.substr(slash + 1);
    }

    std::string out;
    out.reserve(raw.size());
    for (unsigned char c : raw) {
        if (c < 0x20 || c == 0x7f) {
            continue;
        }
        if (c >= 0x80) {
            out += static_cast<char>(c);
            continue;
        }
        switch (c) {
            case '<': case '>': case ':': case '"':
            case '/': case '\\': case '|': case '?': case '*':
                continue;
            default:
                out += static_cast<char>(c);
                break;
        }
    }

    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    if (out == "." || out == "..") {
        out.clear();
    }

    constexpr std::size_t kMaxNameBytes = 180;
    if (out.size() > kMaxNameBytes) {
        std::size_t dot = out.find_last_of('.');
        std::string ext;
        if (dot != std::string::npos && dot > 0 && (out.size() - dot) <= 20) {
            ext = out.substr(dot);
            out.resize(kMaxNameBytes - ext.size());
            out += ext;
        } else {
            out.resize(kMaxNameBytes);
        }
        // Avoid cutting in the middle of a UTF-8 code point.
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) {
            out.pop_back();
        }
    }
    return out;
}

bool is_within(const fs::path& root, const fs::path& candidate) {
    std::error_code ec;
    const fs::path base = fs::weakly_canonical(root, ec);
    if (ec) return false;
    const fs::path target = fs::weakly_canonical(candidate, ec);
    if (ec) return false;

    auto base_it = base.begin();
    auto target_it = target.begin();
    for (; base_it != base.end(); ++base_it, ++target_it) {
        if (target_it == target.end() || *base_it != *target_it) {
            return false;
        }
    }
    return true;
}

fs::path unique_upload_path(const fs::path& dir, const std::string& filename) {
    std::error_code ec;
    const fs::path stem = fs::path(filename).stem();
    const fs::path ext = fs::path(filename).extension();

    fs::path candidate = dir / filename;
    if (!fs::exists(candidate, ec)) {
        return candidate;
    }

    for (int index = 1; index < 1000; ++index) {
        candidate = dir / (stem.string() + "_" + std::to_string(index) + ext.string());
        if (!fs::exists(candidate, ec)) {
            return candidate;
        }
    }
    return {};
}

std::string format_bytes(std::uintmax_t bytes) {
    if (bytes < 1024) return std::to_string(bytes) + " B";
    if (bytes < 1024 * 1024) return std::to_string(bytes / 1024) + " KiB";
    return std::to_string(bytes / (1024 * 1024)) + " MiB";
}

struct Config {
    std::string host = "0.0.0.0";
    int port = kDefaultPort;
    fs::path static_dir;
    fs::path desktop_dir;
};

fs::path resolve_base_dir(const char* argv0) {
    std::error_code ec;
    if (argv0 != nullptr && argv0[0] != '\0') {
        fs::path exe = fs::absolute(fs::path(argv0), ec);
        if (!ec) {
            fs::path dir = exe.parent_path();
            if (dir.filename() == "bin") {
                dir = dir.parent_path();
            }
            if (fs::is_directory(dir / "static", ec) ||
                fs::is_directory(dir / "src" / "static", ec)) {
                return dir;
            }
        }
    }
    // Last-resort fallback when the executable sits in an unexpected layout.
    // Use the working directory instead of embedding a build-machine path.
    std::error_code cwd_ec;
    fs::path cwd = fs::current_path(cwd_ec);
    return cwd_ec ? fs::path(".") : cwd;
}

fs::path resolve_static_dir(const fs::path& base_dir) {
    std::error_code ec;
    // Installed layout keeps static assets next to the exe; source tree uses src/static.
    if (fs::is_directory(base_dir / "static", ec)) {
        return base_dir / "static";
    }
    return base_dir / "src" / "static";
}

std::optional<int> parse_port(std::string_view text) {
    if (text.empty() || text.size() > 5) return std::nullopt;
    int value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return std::nullopt;
        value = value * 10 + (c - '0');
    }
    if (value < 1 || value > 65535) return std::nullopt;
    return value;
}

bool parse_args(int argc, char* argv[], Config& cfg) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            std::cout << "FileTransferAgent (native ISO C++23, cpp-httplib)\n"
                      << "Usage: FileTransferAgent.exe [options]\n"
#ifdef _WIN32
                      << "  -k <cmd>             install|uninstall|start|stop|restart|status\n"
#endif
                      << "  --host <addr>        Bind address (default: 0.0.0.0)\n"
                      << "  --port <1-65535>     Listen port (default: 8888)\n"
                      << "  --static-dir <path>   Static web root (default: ./static, ./src/static)\n"
                      << "  --desktop-dir <path> Override auto-detected Desktop folder\n";
            return false;
        }
        if (i + 1 >= argc) {
            std::cerr << "Missing value for option: " << arg << '\n';
            return false;
        }
        const std::string_view value = argv[++i];
        if (arg == "--host") {
            cfg.host = std::string(value);
        } else if (arg == "--port") {
            const auto port = parse_port(value);
            if (!port) {
                std::cerr << "Invalid port: " << value << '\n';
                return false;
            }
            cfg.port = *port;
        } else if (arg == "--static-dir") {
            cfg.static_dir = fs::path(value);
        } else if (arg == "--desktop-dir") {
            cfg.desktop_dir = fs::path(value);
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            return false;
        }
    }
    return true;
}

void serve_static(const Config& cfg, httplib::Response& res,
                  const std::string& relative) {
    if (relative.empty() || relative.find('\\') != std::string::npos ||
        relative.find("..") != std::string::npos || relative.front() == '/') {
        send_json(res, 400, R"({"ok":false,"error":"Invalid static resource path"})");
        return;
    }

    const fs::path candidate = cfg.static_dir / relative;
    if (!is_within(cfg.static_dir, candidate)) {
        send_json(res, 403, R"({"ok":false,"error":"Forbidden"})");
        return;
    }

    std::error_code ec;
    if (!fs::is_regular_file(candidate, ec)) {
        send_json(res, 404, R"({"ok":false,"error":"Static resource not found"})");
        return;
    }

    std::ifstream file(candidate, std::ios::binary);
    if (!file) {
        send_json(res, 500, R"({"ok":false,"error":"Unable to read static resource"})");
        return;
    }
    std::string body((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    res.set_header("X-Content-Type-Options", "nosniff");
    res.set_content(std::move(body), mime_type(candidate));
}

std::uintmax_t count_uploaded_files(const fs::path& desktop_dir) {
    std::uintmax_t count = 0;
    std::error_code ec;
    for (const auto subject : kSubjects) {
        for (const auto& entry : fs::directory_iterator(desktop_dir / std::string(subject), ec)) {
            if (entry.is_regular_file(ec)) {
                ++count;
            }
        }
    }
    return count;
}

void setup_routes(httplib::Server& svr, const Config& cfg) {
    svr.Get("/", [&](const httplib::Request& /*req*/, httplib::Response& res) {
        serve_static(cfg, res, "index.html");
    });

    svr.Get("/index.html", [&](const httplib::Request& /*req*/, httplib::Response& res) {
        serve_static(cfg, res, "index.html");
    });

    svr.Get("/favicon.ico", [&](const httplib::Request& /*req*/, httplib::Response& res) {
        serve_static(cfg, res, "FileTransferAgent.ico");
    });

    svr.Get(R"(/static/(.*))", [&](const httplib::Request& req, httplib::Response& res) {
        serve_static(cfg, res, req.matches[1].str());
    });

    svr.Get("/health", [&](const httplib::Request& /*req*/, httplib::Response& res) {
        const std::string body =
            R"({"ok":true,"service":"FileTransferAgent","protocol":"cpp-httplib/)" +
            std::string(CPPHTTPLIB_VERSION) + R"(","standard":"ISO C++23","port":)" +
            std::to_string(cfg.port) + R"(,"files":)" +
            std::to_string(count_uploaded_files(cfg.desktop_dir)) +
            R"(,"max_file_size":)" + std::to_string(kMaxSingleFileBytes) + "}";
        send_json(res, 200, body);
    });

    svr.Get("/api/files", [&](const httplib::Request& /*req*/, httplib::Response& res) {
        std::vector<std::pair<std::string, fs::directory_entry>> entries;
        std::error_code ec;
        for (const auto subject : kSubjects) {
            const std::string subject_name(subject);
            for (const auto& entry : fs::directory_iterator(cfg.desktop_dir / subject_name, ec)) {
                if (entry.is_regular_file(ec)) {
                    entries.emplace_back(subject_name, entry);
                }
            }
        }

        std::string items;
        for (const auto& [subject_name, entry] : entries) {
            const std::string name = entry.path().filename().string();
            const auto size = entry.file_size(ec);
            const auto mtime = fs::last_write_time(entry.path(), ec);
            const auto sys_time = std::chrono::clock_cast<std::chrono::system_clock>(mtime);
            const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
                sys_time.time_since_epoch()).count();
            if (!items.empty()) items += ',';
            items += R"({"subject":)" + json_string(subject_name) +
                     R"(,"name":)" + json_string(name) +
                     R"(,"size":)" + std::to_string(ec ? 0 : size) +
                     R"(,"mtime":)" + std::to_string(seconds) + "}";
        }
        send_json(res, 200, R"({"ok":true,"count":)" + std::to_string(entries.size()) +
                           R"(,"files":[)" + items + "]}");
    });

    svr.Post("/api/upload", [&](const httplib::Request& req, httplib::Response& res) {
        const std::string subject = req.form.get_field("subject", 0);
        if (!is_valid_subject(subject)) {
            send_json(res, 400, R"({"ok":false,"error":"Invalid or missing subject"})");
            return;
        }
        auto files = req.form.get_files("file");
        if (files.empty()) {
            files = req.form.get_files("files");
        }
        if (files.empty()) {
            send_json(res, 400, R"({"ok":false,"error":"No multipart file field named 'file' was provided"})");
            return;
        }
        if (files.size() > kMaxFilesPerRequest) {
            send_json(res, 413, R"({"ok":false,"error":"Too many files in one request"})");
            return;
        }

        const fs::path subject_dir = cfg.desktop_dir / subject;
        std::error_code dir_ec;
        fs::create_directories(subject_dir, dir_ec);
        if (dir_ec) {
            send_json(res, 500, R"({"ok":false,"error":"Unable to create subject folder on Desktop"})");
            return;
        }

        std::string items;
        std::string errors;
        std::size_t succeeded = 0;

        for (const auto& item : files) {
            const std::string original = item.filename;
            const std::string safe_name = sanitize_filename(original);
            if (safe_name.empty()) {
                if (!errors.empty()) errors += ',';
                errors += json_string(original + ": invalid filename");
                continue;
            }
            if (item.content.size() > kMaxSingleFileBytes) {
                if (!errors.empty()) errors += ',';
                errors += json_string(original + ": exceeds 100 MiB limit");
                continue;
            }

            const fs::path target = unique_upload_path(subject_dir, safe_name);
            if (target.empty()) {
                if (!errors.empty()) errors += ',';
                errors += json_string(original + ": unable to allocate a unique filename");
                continue;
            }

            bool written = false;
            std::error_code ec;
            {
                std::ofstream out(target, std::ios::binary | std::ios::trunc);
                if (out) {
                    out.write(item.content.data(), static_cast<std::streamsize>(item.content.size()));
                    out.close();
                    written = out.good();
                }
            }
            if (!written) {
                fs::remove(target, ec);
                if (!errors.empty()) errors += ',';
                errors += json_string(original + ": failed to write file to disk");
                continue;
            }

            const std::string saved_as = target.filename().string();
            if (!items.empty()) items += ',';
            items += R"({"name":)" + json_string(original) +
                     R"(,"saved_as":)" + json_string(saved_as) +
                     R"(,"size":)" + std::to_string(item.content.size()) +
                     R"(,"subject":)" + json_string(subject) + "}";
            ++succeeded;
            log_line("Transfer [" + subject + "] '" + saved_as + "' (" +
                     format_bytes(item.content.size()) + ") -> " + target.string() +
                     " from " + req.remote_addr);
        }

        const std::string body = R"({"ok":)" + std::string(succeeded > 0 ? "true" : "false") +
                                 R"(,"count":)" + std::to_string(succeeded) +
                                 R"(,"subject":)" + json_string(subject) +
                                 R"(,"files":[)" + items + R"(],"errors":[)" + errors + "]}";
        send_json(res, succeeded > 0 ? 200 : 400, body);
    });

    svr.set_error_handler([](const httplib::Request& /*req*/, httplib::Response& res) {
        if (!res.body.empty()) return;
        const std::string body = R"({"ok":false,"status":)" +
                                 std::to_string(res.status) + "}";
        send_json(res, res.status, body);
    });

    svr.set_exception_handler([](const httplib::Request& /*req*/, httplib::Response& res,
                                 std::exception_ptr /*ep*/) {
        send_json(res, 500, R"({"ok":false,"error":"Internal server error"})");
    });
}

} // namespace

int run_server(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    Config cfg;
    const fs::path base_dir = resolve_base_dir(argc > 0 ? argv[0] : nullptr);
    init_file_logging(base_dir);
    cfg.static_dir = resolve_static_dir(base_dir);
    cfg.desktop_dir = resolve_desktop_dir();
    if (!parse_args(argc, argv, cfg)) {
        return (argc > 1 && (std::string_view(argv[1]) == "--help" ||
                             std::string_view(argv[1]) == "-h"))
                   ? 0 : 2;
    }

    std::error_code ec;
    fs::create_directories(cfg.static_dir, ec);
    if (ec) {
        std::cerr << "Failed to create static directory: " << cfg.static_dir << '\n';
        return 1;
    }

    httplib::Server svr;
#ifdef _WIN32
    // Bind must fail when another process already owns the port. httplib's
    // default SO_REUSEADDR would let a second process listen on Windows.
    svr.set_socket_options([](socket_t sock) {
        BOOL exclusive = TRUE;
        ::setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                     reinterpret_cast<const char*>(&exclusive),
                     static_cast<int>(sizeof(exclusive)));
    });
#endif
    g_server = &svr;
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    svr.set_payload_max_length(kMaxPayloadBytes);
    svr.set_read_timeout(120, 0);
    svr.set_write_timeout(120, 0);
    setup_routes(svr, cfg);

    log_line("FileTransferAgent starting (ISO C++23, cpp-httplib " +
             std::string(CPPHTTPLIB_VERSION) + ")");
    log_line("Static root : " + cfg.static_dir.string());
    log_line("Desktop root: " + cfg.desktop_dir.string());

    if (!svr.bind_to_port(cfg.host, cfg.port)) {
        log_line("Failed to bind on " + cfg.host + ":" + std::to_string(cfg.port));
        return 1;
    }
#ifdef _WIN32
    report_service_status(SERVICE_RUNNING);
#endif
    log_line("Listening   : http://" + cfg.host + ":" + std::to_string(cfg.port) +
             "/ (press Ctrl+C to stop)");
    const bool started = svr.listen_after_bind();
    if (!started) {
        log_line("Failed to listen on " + cfg.host + ":" + std::to_string(cfg.port));
        return 1;
    }
    log_line("Server stopped cleanly.");
    return 0;
}

#ifdef _WIN32
void WINAPI service_main(DWORD /*argc*/, LPWSTR* /*argv*/) {
    g_service_status_handle =
        RegisterServiceCtrlHandlerW(L"FileTransferAgent", service_ctrl_handler);
    if (g_service_status_handle == nullptr) return;

    g_service_status = {};
    g_service_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_service_status.dwCurrentState = SERVICE_START_PENDING;
    g_service_status.dwControlsAccepted =
        SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    report_service_status(SERVICE_START_PENDING, NO_ERROR, 10000);

    const std::wstring wide_exe = module_path_w();
    const int narrow_len = wide_exe.empty()
        ? 0
        : WideCharToMultiByte(CP_UTF8, 0, wide_exe.c_str(), -1,
                              nullptr, 0, nullptr, nullptr);
    std::string exe_path(narrow_len > 0 ? static_cast<std::size_t>(narrow_len) : 1, '\0');
    if (narrow_len > 0) {
        WideCharToMultiByte(CP_UTF8, 0, wide_exe.c_str(), -1,
                            exe_path.data(), narrow_len, nullptr, nullptr);
        exe_path.resize(static_cast<std::size_t>(narrow_len) - 1);
    } else {
        exe_path = "FileTransferAgent.exe";
    }
    char* args[] = {exe_path.data()};
    const int result = run_server(1, args);
    g_server = nullptr;
    report_service_status(SERVICE_STOPPED,
                          result == 0 ? NO_ERROR : ERROR_SERVICE_SPECIFIC_ERROR);
}
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
    if (argc >= 3 && std::string_view(argv[1]) == "-k") {
        const std::string_view cmd(argv[2]);
        if (cmd == "install") return service_install();
        if (cmd == "uninstall") return service_uninstall();
        if (cmd == "start") return service_start();
        if (cmd == "stop") return service_stop();
        if (cmd == "restart") {
            return service_stop() == 0 ? service_start() : 1;
        }
        if (cmd == "status") return service_status();
        std::cerr << "Unknown -k command: " << cmd << '\n'
                  << "Usage: FileTransferAgent.exe -k "
                     "install|uninstall|start|stop|restart|status\n";
        return 2;
    }
    SERVICE_TABLE_ENTRYW table[] = {
        {const_cast<LPWSTR>(L"FileTransferAgent"), service_main},
        {nullptr, nullptr}};
    if (StartServiceCtrlDispatcherW(table)) return 0;
    if (GetLastError() != ERROR_FAILED_SERVICE_CONTROLLER_CONNECT) {
        std::cerr << "StartServiceCtrlDispatcherW failed: " << GetLastError() << '\n';
        return 1;
    }
#endif
    return run_server(argc, argv);
}
