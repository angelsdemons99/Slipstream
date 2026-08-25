#include "../include/socket.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstring>
#include <string>

#ifdef _WIN32
constexpr socket_handle kInvalidSocket = INVALID_SOCKET;

void close_handle(const socket_handle handle)
{
  if (handle != kInvalidSocket)
  {
    closesocket(static_cast<SOCKET>(handle));
  }
}
#else
constexpr socket_handle kInvalidSocket = -1;

void close_handle(const socket_handle handle)
{
  if (handle != kInvalidSocket)
  {
    ::close(handle);
  }
}
#endif

SocketInit::SocketInit()
{
#ifdef _WIN32
  WSADATA wsa_data{};
  ok_ = WSAStartup(MAKEWORD(2, 2), &wsa_data) == 0;
#else
  ok_ = true;
#endif
}

SocketInit::~SocketInit()
{
#ifdef _WIN32
  if (ok_)
  {
    WSACleanup();
  }
#endif
}

bool SocketInit::ok() const
{
  return ok_;
}

TcpSocket::TcpSocket()
  : handle_(kInvalidSocket)
{
}

TcpSocket::TcpSocket(const socket_handle handle)
  : handle_(handle)
{
}

TcpSocket::~TcpSocket()
{
  close();
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept
  : handle_(other.handle_)
{
  other.handle_ = kInvalidSocket;
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept
{
  if (this != &other)
  {
    close();
    handle_ = other.handle_;
    other.handle_ = kInvalidSocket;
  }
  return *this;
}

std::optional<TcpSocket> TcpSocket::connect_to(const char* host, const std::uint16_t port)
{
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_TCP;

  addrinfo* result = nullptr;
  const std::string port_string = std::to_string(port);
  if (getaddrinfo(host, port_string.c_str(), &hints, &result) != 0)
  {
    return std::nullopt;
  }

  socket_handle handle = kInvalidSocket;
  for (addrinfo* cursor = result; cursor != nullptr; cursor = cursor->ai_next)
  {
#ifdef _WIN32
    handle = static_cast<socket_handle>(socket(cursor->ai_family, cursor->ai_socktype, cursor->ai_protocol));
#else
    handle = socket(cursor->ai_family, cursor->ai_socktype, cursor->ai_protocol);
#endif
    if (handle == kInvalidSocket)
    {
      continue;
    }

    if (connect(static_cast<SOCKET>(handle), cursor->ai_addr, static_cast<int>(cursor->ai_addrlen)) == 0)
    {
      break;
    }

    close_handle(handle);
    handle = kInvalidSocket;
  }

  freeaddrinfo(result);

  if (handle == kInvalidSocket)
  {
    return std::nullopt;
  }

  return TcpSocket(handle);
}

int TcpSocket::send_bytes(const std::uint8_t* data, const std::size_t size)
{
  if (!valid())
  {
    return -1;
  }

#ifdef _WIN32
  const int sent = ::send(static_cast<SOCKET>(handle_), reinterpret_cast<const char*>(data), static_cast<int>(size), 0);
#else
  const ssize_t sent = ::send(handle_, data, size, 0);
#endif
  return static_cast<int>(sent);
}

int TcpSocket::recv_bytes(std::uint8_t* data, const std::size_t capacity)
{
  if (!valid())
  {
    return -1;
  }

#ifdef _WIN32
  const int received = ::recv(static_cast<SOCKET>(handle_), reinterpret_cast<char*>(data), static_cast<int>(capacity), 0);
#else
  const ssize_t received = ::recv(handle_, data, capacity, 0);
#endif
  return static_cast<int>(received);
}

void TcpSocket::close()
{
  if (!valid())
  {
    return;
  }

#ifdef _WIN32
  closesocket(static_cast<SOCKET>(handle_));
#else
  ::close(handle_);
#endif
  handle_ = kInvalidSocket;
}

bool TcpSocket::valid() const
{
  return handle_ != kInvalidSocket;
}

TcpListener::TcpListener()
  : handle_(kInvalidSocket)
{
}

TcpListener::~TcpListener()
{
  close();
}

bool TcpListener::bind_and_listen(const char* host, const std::uint16_t port, const int backlog)
{
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_TCP;
#ifdef _WIN32
  hints.ai_flags = AI_PASSIVE;
#endif

  addrinfo* result = nullptr;
  const std::string port_string = std::to_string(port);
  if (getaddrinfo(host, port_string.c_str(), &hints, &result) != 0)
  {
    return false;
  }

  socket_handle handle = kInvalidSocket;
  for (addrinfo* cursor = result; cursor != nullptr; cursor = cursor->ai_next)
  {
#ifdef _WIN32
    handle = static_cast<socket_handle>(socket(cursor->ai_family, cursor->ai_socktype, cursor->ai_protocol));
#else
    handle = socket(cursor->ai_family, cursor->ai_socktype, cursor->ai_protocol);
#endif
    if (handle == kInvalidSocket)
    {
      continue;
    }

    const int reuse = 1;
    setsockopt(
      static_cast<SOCKET>(handle),
      SOL_SOCKET,
      SO_REUSEADDR,
      reinterpret_cast<const char*>(&reuse),
      sizeof(reuse));

    if (bind(static_cast<SOCKET>(handle), cursor->ai_addr, static_cast<int>(cursor->ai_addrlen)) == 0)
    {
      break;
    }

#ifdef _WIN32
    closesocket(static_cast<SOCKET>(handle));
#else
    ::close(handle);
#endif
    handle = kInvalidSocket;
  }

  freeaddrinfo(result);

  if (handle == kInvalidSocket)
  {
    return false;
  }

  if (listen(static_cast<SOCKET>(handle), backlog) != 0)
  {
#ifdef _WIN32
    closesocket(static_cast<SOCKET>(handle));
#else
    ::close(handle);
#endif
    return false;
  }

  handle_ = handle;
  return true;
}

std::optional<TcpSocket> TcpListener::accept()
{
  if (!valid())
  {
    return std::nullopt;
  }

#ifdef _WIN32
  const SOCKET client = ::accept(static_cast<SOCKET>(handle_), nullptr, nullptr);
  if (client == INVALID_SOCKET)
  {
    return std::nullopt;
  }
  return TcpSocket(static_cast<socket_handle>(client));
#else
  const int client = ::accept(handle_, nullptr, nullptr);
  if (client == kInvalidSocket)
  {
    return std::nullopt;
  }
  return TcpSocket(client);
#endif
}

void TcpListener::close()
{
  if (!valid())
  {
    return;
  }

#ifdef _WIN32
  closesocket(static_cast<SOCKET>(handle_));
#else
  ::close(handle_);
#endif
  handle_ = kInvalidSocket;
}

bool TcpListener::valid() const
{
  return handle_ != kInvalidSocket;
}
