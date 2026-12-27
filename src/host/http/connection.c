/* SPDX-License-Identifier: MIT */
#include "host/http/connection.h"
#include "host/http/request.h"
#include "host/http/url.h"
#include "host/system/watchdog.h"
#include "host/util/strings.h"

enum {
  IDLE_MS = 8000,
  /* How long to wait for the unit's permission, and how long once it has kept silent. */
  PERMISSION_MS = 3000,
  PERMISSION_AFTER_SILENCE_MS = 200,
  /* The unit may open the way a moment after it was asked. */
  SETTLE_MS = 3000,
};

/* Errors of Winsock */
enum { REFUSED_BY_FIREWALL = 10013, FIRST_LOOKUP_ERROR = 11001, LAST_LOOKUP_ERROR = 11004 };

static struct {
  NetConnection *tls;
  char host[URL_HOST_SIZE]; /* empty: the unit has been asked for no host */
  int firewall_is_open;     /* net_firewall_open was called for this host */
  int for_all_programs;     /* and with the rule for all programs */
  DWORD asked_at;           /* when the unit was asked for the host */
  DWORD used_at;
} connection;

int connection_leads_to(const char *host) {
  return connection.host[0] && str_eq(host, connection.host);
}

void connection_switch_to(const char *host) {
  connection_drop();
  memcpy(connection.host, host, (size_t)str_len(host) + 1);
  const wchar_t *before = watchdog_step(L"asking for the way to a server");
  net_request_host(host); /* if the unit does not take it, the firewall's rule may do alone */
  watchdog_step(before);
  connection.asked_at = GetTickCount();
}

void connection_drop(void) {
  const wchar_t *before = watchdog_step(L"closing a connection");
  connection_close();
  if (connection.firewall_is_open) {
    watchdog_step(L"closing the firewall");
    net_firewall_close();
  }
  connection.firewall_is_open = 0;
  if (connection.host[0]) {
    watchdog_step(L"giving back the way to a server");
    net_release_host();
  }
  connection.host[0] = 0;
  watchdog_step(before);
}

void connection_drop_if_idle(void) {
  if (connection.host[0] && GetTickCount() - connection.used_at > IDLE_MS) {
    connection_drop();
  }
}

void connection_after_request(void) {
  if (!connection.firewall_is_open) {
    net_release_host();
    connection.host[0] = 0;
  }
}

const char *connection_host(void) {
  return connection.host;
}

NetConnection *connection_tls(void) {
  return connection.tls;
}

void connection_close(void) {
  net_tls_close(connection.tls);
  connection.tls = 0;
}

void connection_give_up(void) {
  connection_close();
  net_firewall_close();
  connection.firewall_is_open = 0;
}

void connection_used(void) {
  connection.used_at = GetTickCount();
}

static void wait_for_permission(void) {
  static int was_silent; /* this unit gives no answer, so the next wait is short */
  DWORD start = GetTickCount();
  DWORD patience = was_silent ? PERMISSION_AFTER_SILENCE_MS : PERMISSION_MS;
  int answer = net_request_result();
  while (answer < 0 && GetTickCount() - start < patience) {
    Sleep(20);
    answer = net_request_result();
  }
  was_silent = answer < 0;
  net_trace.answer = answer;
  ihu_log(L"[net] the unit answers %d", answer);
}

/* This unit needs the rule for all programs: it did not take the other one, or that did not help.
 */
static int needs_rule_for_all;

static void use_rule_for_all(void) {
  connection.for_all_programs = 1;
  net_trace.all = net_firewall_open(1);
}

/* The rule for this program alone is the modest one, and no car has been seen to take it. The rule
 * for all programs is what the Store uses, and it works in a car. If neither is taken, the unit's
 * own permission may still be enough: what counts is whether there is a connection. */
static void open_firewall(void) {
  net_trace.own = NET_UNTRIED;
  net_trace.all = NET_UNTRIED;
  connection.for_all_programs = 0;
  if (!needs_rule_for_all) {
    net_trace.own = net_firewall_open(0);
    needs_rule_for_all = net_trace.own != 0;
  }
  if (needs_rule_for_all) {
    use_rule_for_all();
  }
  connection.firewall_is_open = 1;
}

/* Lookups and connections that the firewall stops look like this. */
static int may_be_the_firewall(int result) {
  return result == -REFUSED_BY_FIREWALL || result == -NET_ERROR_LOOKUP_TIMEOUT ||
         (result <= -FIRST_LOOKUP_ERROR && result >= -LAST_LOOKUP_ERROR);
}

/* A socket, or minus the error. */
static int connect_socket(void) {
  NetRoute route;
  if (!connection.firewall_is_open) {
    wait_for_permission();
    open_firewall();
  }
  int result = net_connect(connection.host, &route);
  if (!connection.for_all_programs && may_be_the_firewall(result)) {
    ihu_log(L"[net] %d: now with the rule for all programs", -result);
    net_firewall_close();
    use_rule_for_all();
    result = net_connect(connection.host, &route);
    if (result >= 0) {
      needs_rule_for_all = 1;
    }
  }
  DWORD since_asked = GetTickCount() - connection.asked_at;
  if (result == -REFUSED_BY_FIREWALL && since_asked < SETTLE_MS) {
    Sleep(SETTLE_MS - since_asked);
    result = net_connect(connection.host, &route);
  }
  return result;
}

static int step_that_failed(int result) {
  if (result == -NET_ERROR_NO_SOCKETS) {
    return STEP_SOCKETS;
  }
  return net_trace.lookup ? STEP_NAME : STEP_CONNECT;
}

int connection_open(int *failed_step) {
  int error = 0;
  int result = connect_socket();
  if (result < 0) {
    *failed_step = step_that_failed(result);
    return result;
  }
  *failed_step = STEP_TALK;
  connection.tls = net_tls_open(result, connection.host, &error);
  return error;
}
