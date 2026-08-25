#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#ifdef _WIN32
using socket_handle = std::uintptr_t;
#else
using socket_handle = int;
#endif

class SocketInit {
public:
  SocketInit();
  ~SocketInit();

  SocketInit(const SocketInit&) = delete;
  SocketInit& operator=(const SocketInit&) = delete;

  bool ok() const;

private:
  bool ok_ = false;
};

class TcpSocket {
public:
  TcpSocket();
  explicit TcpSocket(socket_handle handle);
  ~TcpSocket();

  TcpSocket(TcpSocket&& other) noexcept;
  TcpSocket& operator=(TcpSocket&& other) noexcept;

  TcpSocket(const TcpSocket&) = delete;
  TcpSocket& operator=(const TcpSocket&) = delete;

  static std::optional<TcpSocket> connect_to(const char* host, std::uint16_t port);

  int send_bytes(const std::uint8_t* data, std::size_t size);
  int recv_bytes(std::uint8_t* data, std::size_t capacity);

  void close();
  bool valid() const;

private:
  socket_handle handle_;
};

class TcpListener {
public:
  TcpListener();
  ~TcpListener();

  TcpListener(const TcpListener&) = delete;
  TcpListener& operator=(const TcpListener&) = delete;

  bool bind_and_listen(const char* host, std::uint16_t port, int backlog = 1);
  std::optional<TcpSocket> accept();

  void close();
  bool valid() const;

private:
  socket_handle handle_;
};
