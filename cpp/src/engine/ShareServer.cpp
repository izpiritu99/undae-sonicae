// Plug-in sharing gateway: see ShareServer.h.
#if defined(_WIN32)
 #include <winsock2.h>
 #include <ws2tcpip.h>
 #include <windows.h>
#endif
#include "ShareServer.h"
#include "PluginHost.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <juce_core/juce_core.h>
#if !defined(_WIN32)
 #include <arpa/inet.h>
 #include <netinet/in.h>
 #include <netinet/tcp.h>
 #include <poll.h>
 #include <sys/socket.h>
 #include <unistd.h>
#endif

namespace us {

namespace {
#if defined(_WIN32)
using SockT = SOCKET;
constexpr SockT kBad = INVALID_SOCKET;
void closeSock(std::intptr_t s) { closesocket((SOCKET)s); }
int pollFds(pollfd* p, int n, int ms) { return WSAPoll(p, (ULONG)n, ms); }
void netInit() { static const bool ok = [] { WSADATA w; return WSAStartup(MAKEWORD(2, 2), &w) == 0; }(); (void)ok; }
constexpr int kSendFlags = 0;
#else
using SockT = int;
constexpr SockT kBad = -1;
void closeSock(std::intptr_t s) { close((int)s); }
int pollFds(pollfd* p, int n, int ms) { return poll(p, (nfds_t)n, ms); }
void netInit() {}
 #if defined(__APPLE__)
constexpr int kSendFlags = 0;
 #else
constexpr int kSendFlags = MSG_NOSIGNAL;
 #endif
#endif
void noDelay(std::intptr_t s) { int one = 1; setsockopt((SockT)s, IPPROTO_TCP, TCP_NODELAY, (const char*)&one, sizeof one); }
void noSigPipe([[maybe_unused]] std::intptr_t s) {
#if defined(__APPLE__)
    int one = 1; setsockopt((int)s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
}
bool sendAll(std::intptr_t s, const char* p, size_t n) { while (n) { const auto k = send((SockT)s, p, (int)std::min<size_t>(n, 1 << 20), kSendFlags); if (k <= 0) return false; p += k; n -= (size_t)k; } return true; }
bool sendStr(std::intptr_t s, const std::string& t) { return sendAll(s, t.data(), t.size()); }
bool readable(std::intptr_t s, int ms) { pollfd p{}; p.fd = (SockT)s; p.events = POLLIN; return pollFds(&p, 1, ms) > 0; }
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string trim(const std::string& s) { const auto a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t\r"); return a == std::string::npos ? std::string() : s.substr(a, b - a + 1); }
const char* kCors = "Access-Control-Allow-Origin: *\r\nAccess-Control-Allow-Headers: *\r\nCache-Control: no-store\r\n";
std::string reply(const char* status, const std::string& body = {}, bool json = false) {
    return std::string("HTTP/1.1 ") + status + "\r\n" + kCors + (json ? "Content-Type: application/json\r\n" : "") + "Content-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
}
std::intptr_t dialLocal(int port) {   // TCP to 127.0.0.1:port; -1 on failure
    const SockT s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (s == kBad) return -1;
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(s, (sockaddr*)&a, sizeof a)) { closeSock((std::intptr_t)s); return -1; }
    noSigPipe((std::intptr_t)s); return (std::intptr_t)s;
}
// bytes both ways until either side closes
void relay(std::intptr_t a, std::intptr_t b) {
    std::vector<char> buf(1 << 16);
    for (;;) {
        pollfd p[2]{}; p[0].fd = (SockT)a; p[1].fd = (SockT)b; p[0].events = p[1].events = POLLIN;
        if (pollFds(p, 2, 1000) < 0) return;
        for (int i = 0; i < 2; i++) {
            if (p[i].revents & (POLLERR | POLLNVAL)) return;
            if (!(p[i].revents & (POLLIN | POLLHUP))) continue;
            const auto k = recv(p[i].fd, buf.data(), (int)buf.size(), 0); if (k <= 0) return;
            if (!sendAll(i == 0 ? b : a, buf.data(), (size_t)k)) return;
        }
    }
}
}   // namespace

ShareServer& ShareServer::get() { static ShareServer s; return s; }
ShareServer::~ShareServer() { stop(); }

std::string ShareServer::newCode() { return juce::String(juce::Random::getSystemRandom().nextInt(1000000)).paddedLeft('0', 6).toStdString(); }

std::vector<std::string> ShareServer::addresses() {
    std::vector<std::string> out;
    for (auto& a : juce::IPAddress::getAllAddresses(false)) {
        const auto s = a.toString().toStdString();
        const int first = std::atoi(s.c_str());   // loopback, link-local, multicast groups (Windows lists those too)
        if (first == 127 || first == 0 || first >= 224 || s.rfind("169.254.", 0) == 0) continue;
        if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
    return out;
}

std::string ShareServer::start(int port, const std::string& c) {
    stop(); netInit();
    { std::lock_guard<std::mutex> lk(m); code = c; err.clear(); }
    portNo = port;
    const SockT s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    auto fail = [&](const std::string& e) { if (s != kBad) closeSock((std::intptr_t)s); std::lock_guard<std::mutex> lk(m); err = e; return e; };
    if (s == kBad) return fail("Could not open a network socket");
#if defined(_WIN32)
    BOOL one = TRUE; setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&one, sizeof one);   // a second copy on the same port fails
#else
    int one = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(s, (sockaddr*)&a, sizeof a)) return fail("Port " + std::to_string(port) + " is already in use");
    if (::listen(s, 16)) return fail("Could not listen on port " + std::to_string(port));
    lfd = (std::intptr_t)s; quit = false; listening = true;
    th = std::thread([this] {
        while (!quit) {
            if (!readable(lfd, 250)) continue;
            sockaddr_in from{}; socklen_t fl = sizeof from;
            const SockT c = accept((SockT)lfd, (sockaddr*)&from, &fl); if (c == kBad) continue;
            char ip[64] = {}; inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
            noSigPipe((std::intptr_t)c);
            std::thread([this, c, who = std::string(ip)] { serve((std::intptr_t)c, who); }).detach();
        }
    });
    return {};
}

void ShareServer::stop() {
    quit = true;
    if (th.joinable()) th.join();
    if (lfd >= 0) { closeSock(lfd); lfd = -1; }
    listening = false;
}

bool ShareServer::blocked(const std::string& ip) { std::lock_guard<std::mutex> lk(fm); auto it = fails.find(ip); return it != fails.end() && it->second.until > nowMs(); }

bool ShareServer::codeOk(const std::string& given, const std::string& ip) {
    std::string want; { std::lock_guard<std::mutex> lk(m); want = code; }
    unsigned diff = given.size() == want.size() ? 0u : 1u;   // compare every digit, whatever matches
    for (size_t i = 0; i < want.size(); i++) diff |= (unsigned)(uint8_t)want[i] ^ (unsigned)(uint8_t)(i < given.size() ? given[i] : 0);
    if (diff == 0 && !want.empty()) return true;
    std::lock_guard<std::mutex> lk(fm); const double now = nowMs(); auto& f = fails[ip];
    if (now - f.since > 60000) { f.n = 0; f.since = now; }
    if (++f.n >= 10) f.until = now + 60000;
    return false;
}

// One connection: read the request, answer /share.json or pipe a WebSocket through to a host.
void ShareServer::serve(std::intptr_t fd, std::string ip) {
    std::string req; char buf[4096]; const double t0 = nowMs();
    while (req.find("\r\n\r\n") == std::string::npos) {
        if (req.size() > 16384 || nowMs() - t0 > 5000) { closeSock(fd); return; }
        if (!readable(fd, 500)) continue;
        const auto k = recv((SockT)fd, buf, (int)sizeof buf, 0); if (k <= 0) { closeSock(fd); return; }
        req.append(buf, (size_t)k);
    }
    const auto he = req.find("\r\n\r\n"); const std::string head = req.substr(he + 4);   // bytes after the headers go on as they are
    std::vector<std::string> lines; { size_t a = 0; const std::string h = req.substr(0, he); while (a <= h.size()) { const auto b = h.find("\r\n", a); lines.push_back(h.substr(a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 2; } }
    std::string method, target; { const auto& l = lines[0]; const auto s1 = l.find(' '), s2 = l.find(' ', s1 + 1); if (s1 != std::string::npos) { method = l.substr(0, s1); target = l.substr(s1 + 1, s2 == std::string::npos ? std::string::npos : s2 - s1 - 1); } }
    const auto q = target.find('?'); const std::string path = target.substr(0, q);
    std::string given; if (q != std::string::npos) for (auto& kv : juce::StringArray::fromTokens(juce::String(target.substr(q + 1)), "&", "")) if (kv.startsWith("code=")) given = juce::URL::removeEscapeChars(kv.substring(5)).toStdString();
    bool upgrade = false; for (size_t i = 1; i < lines.size(); i++) { const auto c = lines[i].find(':'); if (c != std::string::npos && lower(trim(lines[i].substr(0, c))) == "upgrade" && lower(trim(lines[i].substr(c + 1))) == "websocket") upgrade = true; }

    if (!upgrade) {
        std::string out;
        if (method == "OPTIONS") out = reply("204 No Content");
        else if (blocked(ip)) out = reply("429 Too Many Requests");
        else if (path != "/share.json") out = reply("404 Not Found");
        else if (!codeOk(given, ip)) out = reply("403 Forbidden", "{\"ok\":false,\"error\":\"Wrong pairing code\"}", true);
        else {
            auto& hs = HostSet::get(); const auto clap = hs.local("clap"), w64 = hs.local("win"), w32 = hs.local("win32");
            auto* o = new juce::DynamicObject(); juce::var j(o);
            o->setProperty("ok", true); o->setProperty("name", juce::SystemStats::getComputerName());
            o->setProperty("clap", clap.ok()); o->setProperty("bundled", clap.ok() ? juce::var(juce::String::fromUTF8(clap.folder.c_str())) : juce::var());
            auto win = [](const HostEndpoint& e) { if (!e.ok()) return juce::var(); auto* w = new juce::DynamicObject(); w->setProperty("folder", juce::String::fromUTF8(e.folder.c_str())); return juce::var(w); };
            o->setProperty("win", win(w64)); o->setProperty("win32", win(w32)); o->setProperty("winPending", hs.winPending());
            out = reply("200 OK", juce::JSON::toString(j, true).toStdString(), true);
        }
        sendStr(fd, out); closeSock(fd); return;
    }

    const std::string name = path.size() > 1 ? path.substr(1) : std::string();
    const HostEndpoint h = (name == "clap" || name == "win" || name == "win32") ? HostSet::get().local(name) : HostEndpoint();
    if (blocked(ip) || name.empty() || !h.ok() || !codeOk(given, ip)) { sendStr(fd, "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"); closeSock(fd); return; }
    const std::intptr_t up = dialLocal(h.port);
    if (up < 0) { sendStr(fd, "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"); closeSock(fd); return; }
    noDelay(fd); noDelay(up);   // small audio blocks: send each at once
    // the same handshake, with the host's token in place of the code; Origin and Host go (the hosts accept only their own
    // computer's pages; here the code is the check)
    std::string out = "GET /?t=" + h.token + " HTTP/1.1\r\n";
    for (size_t i = 1; i < lines.size(); i++) { const auto c = lines[i].find(':'); if (c == std::string::npos) continue; const auto k = lower(trim(lines[i].substr(0, c))); if (k != "origin" && k != "host") out += lines[i] + "\r\n"; }
    out += "Host: 127.0.0.1\r\n\r\n" + head;
    if (sendStr(up, out)) { open++; relay(fd, up); open--; }
    closeSock(up); closeSock(fd);
}

}   // namespace us
