// Plug-in sharing over the local network (Settings › Plug-ins › Share this computer's plug-ins): other devices (the
// Android app, another computer) use this computer's plug-in hosts through HostSet::useServer. Off until switched on.
// The hosts themselves keep listening on 127.0.0.1 only; this is a small gateway in front of them, the same protocol
// the retired Electron edition spoke (tools/share.js):
//
//   GET /share.json?code=123456          which hosts are running (no host tokens leave this computer)
//   WebSocket /clap|/win|/win32?code=…   piped straight through to that host, with the host's own token added
//
// Every request needs the 6-digit pairing code. Ten wrong codes from one address within a minute lock that address out
// for a minute. Traffic is plain HTTP / WebSocket: meant for a home network.
#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace us {

class ShareServer {
public:
    static constexpr int kDefaultPort = 47800;
    static ShareServer& get();
    ~ShareServer();
    // listen on `port` (restarts if already listening); "" or what went wrong (also kept in error())
    std::string start(int port, const std::string& code);
    void stop();   // stops listening; connections already open keep running until either side closes
    void setCode(const std::string& c) { std::lock_guard<std::mutex> lk(m); code = c; }
    bool running() const { return listening.load(); }
    int clients() const { return open.load(); }
    int port() const { return portNo.load(); }
    std::string error() const { std::lock_guard<std::mutex> lk(m); return err; }
    static std::string newCode();                     // 6 random digits
    static std::vector<std::string> addresses();      // this computer's IPv4 addresses on the network
private:
    mutable std::mutex m; std::string code, err; std::intptr_t lfd = -1; std::thread th;
    std::atomic<bool> listening{ false }, quit{ false }; std::atomic<int> open{ 0 }, portNo{ kDefaultPort };
    struct Fails { int n = 0; double since = 0, until = 0; };
    std::mutex fm; std::map<std::string, Fails> fails;
    bool blocked(const std::string& ip);
    bool codeOk(const std::string& given, const std::string& ip);
    void serve(std::intptr_t fd, std::string ip);
};

}   // namespace us
