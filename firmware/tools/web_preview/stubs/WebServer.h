// Небольшой HTTP-сервер с тем же набором функций, что у WebServer из ядра ESP32. Слушает только 127.0.0.1.
#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <map>
#include <vector>
#include "WiFi.h"
enum HTTPMethod { HTTP_ANY, HTTP_GET, HTTP_POST };
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
extern int g_port;
class WebServer {
 public:
  explicit WebServer(int) {}
  void on(const char* u, HTTPMethod m, std::function<void()> f) { routes_.push_back({u, m, f}); }
  void onNotFound(std::function<void()> f) { nf_ = f; }
  void begin() {
    fd_ = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)g_port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(fd_, (sockaddr*)&a, sizeof(a)) || listen(fd_, 16)) { perror("port"); exit(1); }
  }
  void handleClient() {
    c_ = accept(fd_, nullptr, nullptr);
    if (c_ < 0) return;
    timeval tv{1, 0};   // браузер открывает и запасные соединения без запроса
    setsockopt(c_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    std::string r;
    char b[2048];
    size_t h = std::string::npos, need = 0;
    while (h == std::string::npos || r.size() < h + 4 + need) {
      ssize_t n = recv(c_, b, sizeof(b), 0);
      if (n <= 0) break;
      r.append(b, (size_t)n);
      if (h == std::string::npos && (h = r.find("\r\n\r\n")) != std::string::npos) {
        size_t p = r.find("Content-Length: ");
        if (p == std::string::npos) p = r.find("content-length: ");
        if (p != std::string::npos && p < h) need = (size_t)atol(r.c_str() + p + 16);
      }
    }
    if (h != std::string::npos) serve(r, h);
    close(c_);
  }
  HTTPMethod method() const { return m_; }
  String uri() const { return uri_; }
  String arg(const char* n) const { auto i = args_.find(n); return i == args_.end() ? String("") : String(i->second); }
  struct Client {
    WebServer* s;
    IPAddress remoteIP() { return {"127.0.0.1"}; }
    bool connected() { return true; }
    size_t write(const char* d, size_t n) {
      if (s->done_) fprintf(stderr, "WEB: data after the end of %s\n", s->uri_.c_str());
      s->raw(std::string(d, n));
      return n;
    }
  };
  Client client() { return {this}; }
  String version() const { return "HTTP/1.1"; }
  void setContentLength(size_t n) { chunked_ = n == CONTENT_LENGTH_UNKNOWN; }
  void sendHeader(const char* k, const String& v) { extra_ += std::string(k) + ": " + v.c_str() + "\r\n"; }
  void send(int code, const char* type, const String& body) {
    std::string h = "HTTP/1.1 " + std::to_string(code) + " X\r\nContent-Type: " + type + "\r\nConnection: close\r\n" + extra_;
    h += chunked_ ? "Transfer-Encoding: chunked\r\n\r\n" : "Content-Length: " + std::to_string(body.length()) + "\r\n\r\n";
    raw(h);
    if (!chunked_) raw(body.c_str());
  }
  void sendContent(const String& s) { sendContent(s.c_str(), s.length()); }
  // как в ядре: пустой кусок завершает ответ, всё после него пропадёт
  void sendContent(const char* d, size_t n) {
    if (done_) fprintf(stderr, "WEB: data after the end of %s\n", uri_.c_str());
    if (!n) done_ = true;
    char h[16];
    snprintf(h, sizeof(h), "%zx\r\n", n);
    raw(h + std::string(d, n) + "\r\n");
  }

 private:
  struct Route { std::string u; HTTPMethod m; std::function<void()> f; };
  static std::string dec(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
      if (s[i] == '+') o += ' ';
      else if (s[i] == '%' && i + 2 < s.size()) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
      else o += s[i];
    }
    return o;
  }
  void parse(const std::string& q) {
    for (size_t i = 0; i < q.size();) {
      size_t e = q.find('&', i);
      if (e == std::string::npos) e = q.size();
      size_t k = q.find('=', i);
      if (k < e) args_.emplace(dec(q.substr(i, k - i)), dec(q.substr(k + 1, e - k - 1)));
      i = e + 1;
    }
  }
  void raw(const std::string& s) { for (size_t p = 0; p < s.size();) { ssize_t n = ::send(c_, s.data() + p, s.size() - p, MSG_NOSIGNAL); if (n <= 0) return; p += (size_t)n; } }
  void serve(const std::string& r, size_t h) {
    m_ = r.compare(0, 5, "POST ") == 0 ? HTTP_POST : HTTP_GET;
    size_t a = r.find(' ') + 1, b = r.find(' ', a), q = r.find('?', a);
    std::string path = r.substr(a, std::min(b, q) - a);
    uri_ = path;
    args_.clear();
    extra_.clear();
    chunked_ = done_ = false;
    if (q < b) parse(r.substr(q + 1, b - q - 1));
    if (m_ == HTTP_POST) parse(r.substr(h + 4));
    for (auto& x : routes_) if (x.u == path && (x.m == HTTP_ANY || x.m == m_)) { x.f(); if (chunked_ && !done_) fprintf(stderr, "WEB: %s is not finished\n", path.c_str()); return; }
    nf_();
  }
  std::vector<Route> routes_;
  std::function<void()> nf_;
  std::map<std::string, std::string> args_;
  std::string extra_;
  String uri_;
  HTTPMethod m_ = HTTP_GET;
  bool chunked_ = false, done_ = false;
  int fd_ = -1, c_ = -1;
};
