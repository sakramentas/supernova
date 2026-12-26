/* SPDX-License-Identifier: MIT
 *
 * The rule in the unit's firewall that lets us out: a permit that no other rule overrides. It is
 * the second of the two permissions that a request needs; see net.h.
 */
#include "host/net/net.h"

#include "host/host.h"
#include "host/net/filtering_platform.h"
#include "host/system/library.h"

/* Errors of our own, for the log and the page that tells of a failure */
enum {
  ERROR_NO_FIREWALL_FUNCTIONS = -2,
  ERROR_NO_PROGRAM_ID_FUNCTIONS = -3,
  ERROR_NO_PROGRAM_PATH = -4,
  ERROR_NO_PROGRAM_ID = -5,
};

/* RPC_C_AUTHN_WINNT, the only kind of authentication that FwpmEngineOpen0 is used with here */
enum { AUTHENTICATION_WINNT = 10 };

/* What is let out, as IP protocol and port */
static const struct {
  unsigned char protocol;
  unsigned short port;
} allowed[] = {
    {6, 443}, /* TCP, HTTPS */
    {17, 53}, /* UDP, names */
};

enum { RULES = sizeof allowed / sizeof *allowed };

static struct {
  DWORD (*open)(const wchar_t *server, unsigned service, void *, const WfpSession *, HANDLE *);
  DWORD (*close)(HANDLE engine);
  DWORD (*add_sublayer)(HANDLE engine, const WfpSubLayer *, void *security);
  DWORD (*add_filter)(HANDLE engine, const WfpFilter *, void *security, u64 *id);
  DWORD (*get_program_id)(const wchar_t *path, WfpBlob **id);
  void (*free_memory)(void **memory);
} wfp;

static HANDLE engine; /* the open session, or 0 */

static const WfpName OUR_NAME = {L"Supernova", L"Web pages"};

static int load_functions(void) {
  static const LibraryFunction functions[] = {
      {&wfp.open, L"FwpmEngineOpen0"},
      {&wfp.close, L"FwpmEngineClose0"},
      {&wfp.add_sublayer, L"FwpmSubLayerAdd0"},
      {&wfp.add_filter, L"FwpmFilterAdd0"},
  };
  int result = LIBRARY_LOAD(L"net", L"fwpuclnt.dll", functions);
  return result == LIBRARY_COMPLETE ? 0 : ERROR_NO_FIREWALL_FUNCTIONS;
}

/* The name by which the firewall knows this program. Free it with wfp.free_memory. No car has been
 * seen yet that takes a rule with it. */
static int get_program_id(WfpBlob **id) {
  static const LibraryFunction functions[] = {
      {&wfp.get_program_id, L"FwpmGetAppIdFromFileName0"},
      {&wfp.free_memory, L"FwpmFreeMemory0"},
  };
  wchar_t path[300];
  if (LIBRARY_LOAD(L"net", L"fwpuclnt.dll", functions) != LIBRARY_COMPLETE) {
    return ERROR_NO_PROGRAM_ID_FUNCTIONS;
  }
  if (!GetModuleFileNameW(0, path, 300)) {
    return ERROR_NO_PROGRAM_PATH;
  }
  int error = (int)wfp.get_program_id(path, id);
  if (!error && !*id) {
    error = ERROR_NO_PROGRAM_ID;
  }
  if (error) {
    ihu_log(L"[net] firewall: no name for this program, 0x%x", error);
  }
  return error;
}

/* Lets one protocol and port out. program_id 0: for all programs. */
static int add_rule(const Guid *sublayer, unsigned char protocol, unsigned short port,
                    WfpBlob *program_id) {
  static u64 highest_weight = ~0ull;
  u64 id = 0;
  WfpCondition conditions[3] = {
      {WFP_CONDITION_PROTOCOL, WFP_MATCH_EQUAL, {.type = WFP_UINT8, .uint8 = protocol}},
      {WFP_CONDITION_REMOTE_PORT, WFP_MATCH_EQUAL, {.type = WFP_UINT16, .uint16 = port}},
      {WFP_CONDITION_PROGRAM, WFP_MATCH_EQUAL, {.type = WFP_BYTE_BLOB, .blob = program_id}},
  };
  WfpFilter filter = {
      .display = OUR_NAME,
      .flags = WFP_FILTER_FINAL,
      .layer = WFP_LAYER_CONNECT_V4,
      .sublayer = *sublayer,
      .weight = {.type = WFP_UINT64, .uint64 = &highest_weight},
      .condition_count = program_id ? 3 : 2,
      .conditions = conditions,
      .action = {.type = WFP_ACTION_PERMIT},
  };
  return (int)wfp.add_filter(engine, &filter, 0, &id);
}

/* Opens the session and adds the rules to it. */
static int add_rules(WfpBlob *program_id) {
  /* Dynamic: the rules go with the session, also after a crash of this program. */
  WfpSession session = {.display = OUR_NAME, .flags = WFP_SESSION_DYNAMIC};
  WfpSubLayer sublayer = {
      .key = {0x5e1a7b52, 0x90c4, 0x4d0e, {0xa3, 0x1f, 0x6b, 0x28, 0xd4, 0x77, 0x0c, 0}},
      .display = OUR_NAME,
      .weight = 0xffff,
  };
  /* Two apps must not share the name of a rule, and one program serves many apps. */
  sublayer.key.d[7] = (BYTE)host_package_id();

  int error = (int)wfp.open(0, AUTHENTICATION_WINNT, 0, &session, &engine);
  if (error) {
    engine = 0;
    ihu_log(L"[net] firewall: cannot be opened, 0x%x", error);
    return error;
  }
  error = (int)wfp.add_sublayer(engine, &sublayer, 0);
  for (int i = 0; i < RULES && !error; i++) {
    error = add_rule(&sublayer.key, allowed[i].protocol, allowed[i].port, program_id);
  }
  return error;
}

int net_firewall_open(int for_all_programs) {
  WfpBlob *program_id = 0;
  int error = load_functions();
  if (!error && !for_all_programs) {
    error = get_program_id(&program_id);
  }
  if (error) {
    return error;
  }
  error = add_rules(program_id);
  if (program_id) {
    wfp.free_memory((void **)&program_id);
  }
  ihu_log(L"[net] firewall for %s: 0x%x", for_all_programs ? L"all programs" : L"this program",
          error);
  if (error) {
    net_firewall_close();
  }
  return error;
}

/* Not inline: the compiler would make a conditional call to the system of it (blxne), and with
 * that the simulator loses its way. */
__attribute__((noinline)) void net_firewall_close(void) {
  if (engine) {
    wfp.close(engine);
  }
  engine = 0;
}
