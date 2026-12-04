#ifndef GUFO_CORE_PLATFORM_WIN32_SOCKETS_HPP_
#define GUFO_CORE_PLATFORM_WIN32_SOCKETS_HPP_

#if defined(_WIN32)

#include <winsock2.h>
#include <ws2tcpip.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>

#ifndef _SSIZE_T_DEFINED
#define _SSIZE_T_DEFINED
using ssize_t = std::ptrdiff_t;
#endif

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#ifndef SHUT_RD
#define SHUT_RD SD_RECEIVE
#endif
#ifndef SHUT_WR
#define SHUT_WR SD_SEND
#endif
#ifndef SHUT_RDWR
#define SHUT_RDWR SD_BOTH
#endif

namespace gufo::win32_sock {

inline int close_sock(int fd) noexcept {
  return ::closesocket(static_cast<SOCKET>(fd));
}

inline int set_nonblocking(int fd, bool nb) noexcept {
  u_long mode = nb ? 1UL : 0UL;
  return ::ioctlsocket(static_cast<SOCKET>(fd), FIONBIO, &mode);
}

inline int set_timeout_ms(int fd, int optname, int ms) noexcept {
  DWORD val = ms > 0 ? static_cast<DWORD>(ms) : 0;
  return ::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, optname,
                      reinterpret_cast<const char*>(&val), sizeof(val));
}

inline int get_timeout_ms(int fd, int optname, int* out_ms) noexcept {
  DWORD val = 0;
  int len = sizeof(val);
  const int r = ::getsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, optname,
                             reinterpret_cast<char*>(&val), &len);
  if (r == 0 && out_ms) {
    *out_ms = static_cast<int>(val);
  }
  return r;
}

inline bool last_would_block() noexcept {
  const int e = WSAGetLastError();
  return e == WSAEWOULDBLOCK || e == WSAETIMEDOUT;
}

inline bool last_eintr() noexcept {
  return WSAGetLastError() == WSAEINTR;
}

inline int poll_one(int fd, short events, short* revents,
                    int timeout_ms) noexcept {
  WSAPOLLFD pfd{};
  pfd.fd = static_cast<SOCKET>(fd);
  pfd.events = events;
  pfd.revents = 0;
  const int r = ::WSAPoll(&pfd, 1, timeout_ms);
  if (revents) {
    *revents = pfd.revents;
  }
  return r;
}

inline ssize_t sock_recv(int fd, void* buf, std::size_t len,
                         int flags = 0) noexcept {
  const int chunk = len > 0x40000000u ? 0x40000000 : static_cast<int>(len);
  return static_cast<ssize_t>(
      ::recv(static_cast<SOCKET>(fd), static_cast<char*>(buf), chunk, flags));
}

inline ssize_t sock_send(int fd, const void* buf, std::size_t len,
                         int flags = 0) noexcept {
  const int chunk = len > 0x40000000u ? 0x40000000 : static_cast<int>(len);
  return static_cast<ssize_t>(::send(
      static_cast<SOCKET>(fd), static_cast<const char*>(buf), chunk, flags));
}

}  // namespace gufo::win32_sock

#endif  // _WIN32
#endif  // GUFO_CORE_PLATFORM_WIN32_SOCKETS_HPP_
