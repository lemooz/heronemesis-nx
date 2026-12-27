// Marvel Nemesis NX: Automatic GitHub Release updater using native Horizon OS SSL + BSD sockets.
// Runs in a detached background thread on boot (and on demand via Port Menu -> Check for Updates).
// Never blocks startup or gameplay; exits silently if offline.
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <switch.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "build_info.h"
#include "core/log.h"

namespace updater {

namespace {

constexpr const char* kRepoApiUrl = "https://api.github.com/repos/lemooz/heronemesis-nx/releases/latest";

std::mutex g_banner_m;
std::string g_banner;
std::chrono::steady_clock::time_point g_banner_until{};
std::atomic<bool> g_running{false};
std::atomic<bool> g_update_ready{false};
std::atomic<bool> g_restart_requested{false};
std::string g_installed_tag;

void SetBanner(const std::string& msg, int seconds = 10) {
    std::lock_guard lock(g_banner_m);
    g_banner = msg;
    g_banner_until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
}

struct ParsedUrl {
    std::string host;
    std::string port = "443";
    std::string path = "/";
    bool valid = false;
};

ParsedUrl ParseHttpsUrl(const std::string& url) {
    ParsedUrl out;
    const std::string prefix = "https://";
    if (url.rfind(prefix, 0) != 0) return out;
    size_t host_start = prefix.size();
    size_t slash = url.find('/', host_start);
    std::string authority = (slash == std::string::npos) ? url.substr(host_start) : url.substr(host_start, slash - host_start);
    out.path = (slash == std::string::npos) ? "/" : url.substr(slash);
    size_t colon = authority.find(':');
    if (colon != std::string::npos) {
        out.host = authority.substr(0, colon);
        out.port = authority.substr(colon + 1);
    } else {
        out.host = authority;
    }
    out.valid = !out.host.empty();
    return out;
}

bool ParseSemver(const std::string& raw, int& maj, int& minv, int& pat) {
    maj = minv = pat = 0;
    size_t i = 0;
    while (i < raw.size() && (raw[i] == 'v' || raw[i] == 'V' || std::isspace((unsigned char)raw[i]))) i++;
    if (i >= raw.size() || !std::isdigit((unsigned char)raw[i])) return false;
    return std::sscanf(raw.c_str() + i, "%d.%d.%d", &maj, &minv, &pat) >= 2;
}

bool IsNewerVersion(const std::string& remote_tag, const std::string& local_ver) {
    int r1 = 0, r2 = 0, r3 = 0, l1 = 0, l2 = 0, l3 = 0;
    if (!ParseSemver(remote_tag, r1, r2, r3) || !ParseSemver(local_ver, l1, l2, l3)) return false;
    if (r1 != l1) return r1 > l1;
    if (r2 != l2) return r2 > l2;
    return r3 > l3;
}

// Extract a JSON string value for a given key (minimal, dependency-free).
std::string JsonStringField(const std::string& json, const std::string& key, size_t start_pos = 0) {
    std::string pat = "\"" + key + "\"";
    size_t k = json.find(pat, start_pos);
    if (k == std::string::npos) return {};
    size_t colon = json.find(':', k + pat.size());
    if (colon == std::string::npos) return {};
    size_t q1 = json.find('"', colon + 1);
    if (q1 == std::string::npos) return {};
    std::string val;
    for (size_t i = q1 + 1; i < json.size(); i++) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            val.push_back(json[++i]);
        } else if (json[i] == '"') {
            return val;
        } else {
            val.push_back(json[i]);
        }
    }
    return {};
}

// Find the first .nro asset browser_download_url in a GitHub Release JSON payload.
std::string FindNroDownloadUrl(const std::string& json) {
    size_t pos = 0;
    while (true) {
        size_t k = json.find("\"browser_download_url\"", pos);
        if (k == std::string::npos) return {};
        std::string url = JsonStringField(json, "browser_download_url", k);
        pos = k + 22;
        if (url.size() >= 4) {
            std::string tail = url.substr(url.size() - 4);
            std::transform(tail.begin(), tail.end(), tail.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (tail == ".nro") return url;
        }
    }
}

bool HttpsGet(const std::string& start_url, std::string* out_body, FILE* out_file, size_t* out_bytes,
              int timeout_sec = 6, int max_redirects = 5) {
    std::string cur_url = start_url;
    for (int redir = 0; redir <= max_redirects; redir++) {
        ParsedUrl u = ParseHttpsUrl(cur_url);
        if (!u.valid) return false;

        struct addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        struct addrinfo* res = nullptr;
        if (getaddrinfo(u.host.c_str(), u.port.c_str(), &hints, &res) != 0 || !res) {
            LOGW("updater: getaddrinfo failed for %s (errno=%d)", u.host.c_str(), errno);
            return false;
        }

        int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
        if (sock < 0) {
            LOGW("updater: socket() failed (errno=%d)", errno);
            freeaddrinfo(res);
            return false;
        }
        struct timeval tv{timeout_sec, 0};
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        if (connect(sock, res->ai_addr, res->ai_addrlen) != 0) {
            LOGW("updater: connect(%s:%s) failed (errno=%d)", u.host.c_str(), u.port.c_str(), errno);
            close(sock);
            freeaddrinfo(res);
            return false;
        }
        freeaddrinfo(res);

        SslContext ctx{};
        SslConnection conn{};
        Result rc = sslCreateContext(&ctx, SslVersion_TlsV12 | SslVersion_TlsV13);
        if (R_FAILED(rc)) rc = sslCreateContext(&ctx, SslVersion_Auto);
        if (R_SUCCEEDED(rc)) rc = sslContextCreateConnection(&ctx, &conn);
        if (R_SUCCEEDED(rc)) rc = sslConnectionSetOption(&conn, SslOptionType_DoNotCloseSocket, true);
        if (R_SUCCEEDED(rc)) {
            // libnx returns -1 with errno==ENOENT when no previous sockfd was bound; must be ignored!
            errno = 0;
            if (socketSslConnectionSetSocketDescriptor(&conn, sock) < 0 && errno != ENOENT) {
                LOGW("updater: SetSocketDescriptor failed (errno=%d)", errno);
                rc = MAKERESULT(Module_Libnx, 1);
            }
        }
        if (R_SUCCEEDED(rc)) rc = sslConnectionSetHostName(&conn, u.host.c_str(), uint32_t(u.host.size()));
        if (R_SUCCEEDED(rc)) rc = sslConnectionSetVerifyOption(&conn, SslVerifyOption_PeerCa | SslVerifyOption_HostName);
        if (R_SUCCEEDED(rc)) rc = sslConnectionDoHandshake(&conn, nullptr, nullptr, nullptr, 0);
        if (R_FAILED(rc)) {
            LOGW("updater: TLS handshake failed for %s (rc=0x%X)", u.host.c_str(), rc);
            sslConnectionClose(&conn);
            sslContextClose(&ctx);
            close(sock);
            return false;
        }

        std::string req = "GET " + u.path + " HTTP/1.1\r\n"
                          "Host: " + u.host + "\r\n"
                          "User-Agent: MarvelNemesisNX/" PORT_VERSION "\r\n"
                          "Accept: application/vnd.github+json, application/octet-stream, */*\r\n"
                          "Connection: close\r\n\r\n";

        size_t sent = 0;
        bool ok = true;
        while (sent < req.size()) {
            u32 n = 0;
            rc = sslConnectionWrite(&conn, req.data() + sent, uint32_t(req.size() - sent), &n);
            if (R_FAILED(rc) || n == 0) {
                ok = false;
                break;
            }
            sent += n;
        }

        std::string header_buf;
        std::vector<uint8_t> buf(32768);
        bool headers_done = false;
        int status_code = 0;
        bool chunked = false;
        std::string location;
        size_t body_bytes = 0;
        std::string chunk_acc;

        auto consume_body = [&](const uint8_t* data, size_t len) -> bool {
            if (!len) return true;
            if (!chunked) {
                body_bytes += len;
                if (out_body) out_body->append(reinterpret_cast<const char*>(data), len);
                if (out_file && std::fwrite(data, 1, len, out_file) != len) return false;
                return true;
            }
            chunk_acc.append(reinterpret_cast<const char*>(data), len);
            for (;;) {
                size_t crlf = chunk_acc.find("\r\n");
                if (crlf == std::string::npos) break;
                size_t csz = 0;
                if (std::sscanf(chunk_acc.substr(0, crlf).c_str(), "%zx", &csz) != 1) break;
                if (csz == 0) {
                    chunk_acc.clear();
                    break;
                }
                if (chunk_acc.size() < crlf + 2 + csz + 2) break;
                const char* ptr = chunk_acc.data() + crlf + 2;
                body_bytes += csz;
                if (out_body) out_body->append(ptr, csz);
                if (out_file && std::fwrite(ptr, 1, csz, out_file) != csz) return false;
                chunk_acc.erase(0, crlf + 2 + csz + 2);
            }
            return true;
        };

        while (ok) {
            u32 got = 0;
            rc = sslConnectionRead(&conn, buf.data(), uint32_t(buf.size()), &got);
            if (R_FAILED(rc) || got == 0) break;
            if (!headers_done) {
                header_buf.append(reinterpret_cast<const char*>(buf.data()), got);
                size_t sep = header_buf.find("\r\n\r\n");
                if (sep == std::string::npos) {
                    if (header_buf.size() > 65536) {
                        ok = false;
                        break;
                    }
                    continue;
                }
                headers_done = true;
                std::string hdrs = header_buf.substr(0, sep);
                std::sscanf(hdrs.c_str(), "HTTP/%*d.%*d %d", &status_code);
                std::string low = hdrs;
                std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return char(std::tolower(c)); });
                if (low.find("transfer-encoding: chunked") != std::string::npos) chunked = true;
                size_t loc_pos = low.find("\r\nlocation:");
                if (loc_pos != std::string::npos) {
                    size_t vstart = loc_pos + 11;
                    while (vstart < hdrs.size() && hdrs[vstart] == ' ') vstart++;
                    size_t vend = hdrs.find("\r\n", vstart);
                    location = hdrs.substr(vstart, vend == std::string::npos ? std::string::npos : vend - vstart);
                }
                if (status_code >= 300 && status_code < 400 && !location.empty()) break;
                if (status_code != 200) {
                    ok = false;
                    break;
                }
                size_t rem_off = sep + 4;
                if (rem_off < header_buf.size()) {
                    ok = consume_body(reinterpret_cast<const uint8_t*>(header_buf.data() + rem_off),
                                      header_buf.size() - rem_off);
                }
                header_buf.clear();
            } else {
                ok = consume_body(buf.data(), got);
            }
        }

        sslConnectionClose(&conn);
        sslContextClose(&ctx);
        close(sock);

        if (status_code >= 300 && status_code < 400 && !location.empty()) {
            cur_url = location;
            if (out_body) out_body->clear();
            if (out_file) {
                std::rewind(out_file);
            }
            continue;
        }
        if (out_bytes) *out_bytes = body_bytes;
        return ok && headers_done && status_code == 200;
    }
    return false;
}

bool ValidateNroFile(const std::filesystem::path& path) {
    FILE* f = std::fopen(path.string().c_str(), "rb");
    if (!f) return false;
    uint8_t hdr[0x20] = {};
    size_t n = std::fread(hdr, 1, sizeof(hdr), f);
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fclose(f);
    return n == sizeof(hdr) && sz > (1 << 20) && std::memcmp(hdr + 0x10, "NRO0", 4) == 0;
}

void RunUpdateCheck(bool manual) {
    if (g_running.exchange(true)) return;
    struct Guard {
        ~Guard() { g_running.store(false); }
    } guard;

    // Do NOT gate on nifmGetInternetConnectionStatus(): Atmosphère DNS MITM / 90DNS blocks
    // Nintendo's connectivity test (ctest.cdn.nintendo.net), making nifm report offline even
    // when Wi-Fi and GitHub are reachable. Connect directly with a short socket timeout instead.
    if (R_FAILED(socketInitializeDefault())) {
        LOGW("updater: socketInitializeDefault failed");
        if (manual) SetBanner("Rede indisponivel no Switch.", 5);
        return;
    }
    if (R_FAILED(sslInitialize(2))) {
        socketExit();
        LOGW("updater: sslInitialize failed");
        if (manual) SetBanner("Servico SSL indisponivel.", 5);
        return;
    }

    LOGI("updater: checking %s (installed v%s)", kRepoApiUrl, PORT_VERSION);
    if (manual) SetBanner("Verificando atualizacoes no GitHub...", 5);

    std::string json;
    bool fetched = HttpsGet(kRepoApiUrl, &json, nullptr, nullptr, 5);
    if (!fetched || json.empty()) {
        LOGI("updater: GitHub release check returned no release (offline or no published release yet)");
        if (manual) SetBanner("Sem resposta do GitHub (offline ou sem release).", 5);
        sslExit();
        socketExit();
        return;
    }

    std::string tag = JsonStringField(json, "tag_name");
    LOGI("updater: latest GitHub release tag=%s (local v%s)", tag.c_str(), PORT_VERSION);
    if (!IsNewerVersion(tag, PORT_VERSION)) {
        if (manual) SetBanner("Marvel Nemesis NX ja esta atualizado (v" PORT_VERSION ").", 5);
        sslExit();
        socketExit();
        return;
    }

    std::string nro_url = FindNroDownloadUrl(json);
    if (nro_url.empty()) {
        LOGI("updater: newer release %s found, no .nro asset attached", tag.c_str());
        SetBanner("Nova versao " + tag + " disponivel no GitHub!", 10);
        sslExit();
        socketExit();
        return;
    }

    LOGI("updater: downloading %s -> %s", tag.c_str(), nro_url.c_str());
    SetBanner("Baixando atualizacao " + tag + "...", 60);

    std::filesystem::path nro_path = app::ExeDir() / (std::string(PORT_NAME) + ".nro");
    std::filesystem::path tmp_path = app::ExeDir() / (std::string(PORT_NAME) + ".nro.new");
    std::filesystem::path bak_path = app::ExeDir() / (std::string(PORT_NAME) + ".nro.bak");

    FILE* f = std::fopen(tmp_path.string().c_str(), "wb");
    size_t downloaded = 0;
    bool dl_ok = f && HttpsGet(nro_url, nullptr, f, &downloaded, 20);
    if (f) std::fclose(f);

    if (!dl_ok || !ValidateNroFile(tmp_path)) {
        LOGW("updater: download failed or invalid NRO (%zu bytes)", downloaded);
        std::error_code ec;
        std::filesystem::remove(tmp_path, ec);
        SetBanner("Falha ao baixar atualizacao " + tag + ".", 8);
        sslExit();
        socketExit();
        return;
    }

    std::error_code ec;
    std::filesystem::remove(bak_path, ec);
    if (std::filesystem::exists(nro_path, ec)) {
        std::filesystem::rename(nro_path, bak_path, ec);
    }
    std::filesystem::rename(tmp_path, nro_path, ec);
    if (ec) {
        LOGE("updater: failed to replace NRO (%s), restoring backup", ec.message().c_str());
        std::filesystem::rename(bak_path, nro_path, ec);
        SetBanner("Erro ao instalar atualizacao " + tag + ".", 8);
    } else {
        {
            std::lock_guard lock(g_banner_m);
            g_installed_tag = tag;
        }
        g_update_ready.store(true, std::memory_order_release);
        LOGI("updater: installed %s (%zu bytes) -> %s", tag.c_str(), downloaded, nro_path.string().c_str());
        SetBanner("Atualizacao " + tag + " instalada! Abra o Menu (L3+R3) para reiniciar.", 15);
    }

    sslExit();
    socketExit();
}

}  // namespace

void StartAsync() {
    std::thread([] { RunUpdateCheck(false); }).detach();
}

std::string BannerText() {
    std::lock_guard lock(g_banner_m);
    if (g_banner.empty()) return {};
    if (std::chrono::steady_clock::now() > g_banner_until) {
        g_banner.clear();
        return {};
    }
    return g_banner;
}

bool UpdateReady() { return g_update_ready.load(std::memory_order_acquire); }

std::string InstalledTag() {
    std::lock_guard lock(g_banner_m);
    return g_installed_tag;
}

void RequestRestart() {
    std::string path = (app::ExeDir() / (std::string(PORT_NAME) + ".nro")).string();
    if (envHasNextLoad()) {
        envSetNextLoad(path.c_str(), path.c_str());
        LOGI("updater: scheduled next load -> %s", path.c_str());
    } else {
        LOGI("updater: envHasNextLoad unavailable, exiting cleanly to apply update");
    }
    g_restart_requested.store(true, std::memory_order_release);
}

bool RestartRequested() { return g_restart_requested.load(std::memory_order_acquire); }

}  // namespace updater

namespace host {
void CheckForUpdates() {
    std::thread([] { updater::RunUpdateCheck(true); }).detach();
}
}  // namespace host
