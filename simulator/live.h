// Lector MQTT mínimo: solo se suscribe a mqttId/state, nunca publica.
#pragma once
#include <string>
#include <cstring>
#include <ctime>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>

struct Live {
  std::string host, user, key, buf;
  bool refused = false;  // El servidor pide usuario, o el que se dio no es correcto
  int fd = -1;
  time_t lastTry = 0, lastPing = 0, lastMessage = 0;

  static std::string packet(uint8_t type, const std::string &body) {
    std::string out(1, (char)type);
    size_t n = body.size();
    do { uint8_t d = n % 128; n /= 128; out += (char)(d | (n ? 128 : 0)); } while (n);
    return out + body;
  }
  static std::string field(const std::string &s) { return std::string{(char)(s.size() >> 8), (char)s.size()} + s; }
  void put(const std::string &s) { if (send(fd, s.data(), s.size(), MSG_NOSIGNAL) < 0) drop(); }
  void drop() { if (fd >= 0) close(fd); fd = -1; buf.clear(); }

  void open() {
    if (time(nullptr) - lastTry < 5 || host.empty()) return;
    lastTry = time(nullptr);
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), "1883", &hints, &res)) return;
    fd = socket(AF_INET, SOCK_STREAM, 0);
    fcntl(fd, F_SETFL, O_NONBLOCK);
    connect(fd, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);
    pollfd p{fd, POLLOUT, 0};
    int err = 0;
    socklen_t len = sizeof err;
    if (poll(&p, 1, 1500) != 1 || getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) || err) { drop(); return; }
    std::string id = "pascale-sim-" + std::to_string(getpid());
    char flags = user.empty() ? 0x02 : (char)0xC2;
    put(packet(0x10, field("MQTT") + std::string{4, flags, 0, 0x3c} + field(id) + (user.empty() ? "" : field(user) + field(key))));
    if (fd >= 0) put(packet(0x82, std::string("\x00\x01", 2) + field(mqttId "/state") + std::string(1, '\0')));
    lastPing = time(nullptr);
  }

  // Llama a onState(json) por cada mensaje recibido
  template <class F> void poll_(F onState) {
    if (fd < 0) { open(); return; }
    if (time(nullptr) - lastPing > 20) { lastPing = time(nullptr); put(std::string("\xc0\x00", 2)); }
    char chunk[4096];
    ssize_t n;
    while (fd >= 0 && (n = recv(fd, chunk, sizeof chunk, 0)) != -1) {
      if (n == 0) { drop(); return; }
      buf.append(chunk, n);
    }
    while (buf.size() >= 2) {
      size_t size = 0, mult = 1, i = 1;
      bool done = false;
      while (i < buf.size() && i < 5 && !done) { uint8_t b = buf[i++]; size += (b & 127) * mult; mult *= 128; done = !(b & 128); }
      if (!done || buf.size() < i + size) break;
      if (((uint8_t)buf[0] >> 4) == 2 && size == 2) refused = buf[i + 1] == 4 || buf[i + 1] == 5;
      if (((uint8_t)buf[0] >> 4) == 3 && size > 2) {
        size_t topic = ((uint8_t)buf[i] << 8) | (uint8_t)buf[i + 1];
        if (2 + topic <= size) { lastMessage = time(nullptr); onState(buf.substr(i + 2 + topic, size - 2 - topic)); }
      }
      buf.erase(0, i + size);
    }
  }
};

// Valor numérico de una llave del JSON plano que publica la báscula; false si falta o es null
static bool jsonNumber(const std::string &json, const char *key, float &out) {
  size_t at = json.find("\"" + std::string(key) + "\":");
  if (at == std::string::npos) return false;
  const char *p = json.c_str() + at + strlen(key) + 3;
  char *end;
  float v = strtof(p, &end);
  if (end == p) return false;
  out = v;
  return true;
}
