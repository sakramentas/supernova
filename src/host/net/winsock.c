/* SPDX-License-Identifier: MIT
 *
 * See winsock.h.
 */
#include "host/net/winsock.h"

#include "host/net/net.h"
#include "host/system/library.h"

Winsock winsock;

/* Versions of Winsock as WSAStartup wants them: the second digit in the upper byte */
enum { WINSOCK_2_2 = 0x202, WINSOCK_1_1 = 0x101 };

static int start(void) {
  static char data[1024]; /* WSADATA, which is smaller */
  static const LibraryFunction functions[] = {
      {&winsock.startup, L"WSAStartup"},
      {&winsock.last_error, L"WSAGetLastError"},
      {&winsock.connect, L"connect"},
      {&winsock.ioctl, L"ioctlsocket"},
      {&winsock.close, L"closesocket"},
      {&winsock.select, L"select"},
      {&winsock.send, L"send"},
      {&winsock.recv, L"recv"},
      {&winsock.getsockopt, L"getsockopt"},
      {&winsock.socket, L"socket"},
      {&winsock.gethostbyname, L"gethostbyname"},
  };
  int error = LIBRARY_LOAD(L"net", L"WS2.dll", functions);
  if (error) {
    return error;
  }
  if (winsock.startup(WINSOCK_2_2, data) == 0) {
    return 0;
  }
  return winsock.startup(WINSOCK_1_1, data);
}

int winsock_start(void) {
  static int is_started;
  if (is_started) {
    return 1;
  }
  /* A failure is not remembered: soon after the unit's start its network may not be there yet. */
  net_trace.sockets = start();
  if (net_trace.sockets) {
    ihu_log(L"[net] no sockets: %d", net_trace.sockets);
    return 0;
  }
  is_started = 1;
  return 1;
}

SocketState winsock_wait(unsigned socket, int for_writing, int seconds) {
  SocketSet wanted = {1, {socket}};
  SocketSet failed = {1, {socket}};
  WaitTime time = {seconds, 0};
  int count =
      winsock.select(0, for_writing ? 0 : &wanted, for_writing ? &wanted : 0, &failed, &time);
  if (count < 0) {
    return SOCKET_FAILED;
  }
  if (count == 0) {
    return SOCKET_TIMED_OUT;
  }
  return failed.count ? SOCKET_FAILED : SOCKET_READY;
}
