/* SPDX-License-Identifier: MIT
 *
 * The parts of the Windows Filtering Platform, the firewall below Windows CE's network, that
 * firewall.c needs. The layouts and values are those of Microsoft's fwptypes.h and fwpmtypes.h,
 * whose names are given behind ours; they are declared by hand, because the SDK does not have
 * them.
 */
#pragma once

#include <ihu/ihu.h>

typedef unsigned long long u64;

typedef struct Guid {
  unsigned a;
  unsigned short b, c;
  BYTE d[8];
} Guid;

/* FWPM_DISPLAY_DATA0: a name for people */
typedef struct WfpName {
  const wchar_t *name;
  const wchar_t *description;
} WfpName;

/* FWP_BYTE_BLOB */
typedef struct WfpBlob {
  unsigned size;
  BYTE *data;
} WfpBlob;

/* FWP_VALUE0 and FWP_CONDITION_VALUE0 */
typedef struct WfpValue {
  int type;

  union {
    unsigned char uint8;
    unsigned short uint16;
    unsigned uint32;
    u64 *uint64;
    WfpBlob *blob;
  };
} WfpValue;

/* FWP_DATA_TYPE: which member of the union is meant */
enum { WFP_UINT8 = 1, WFP_UINT16 = 2, WFP_UINT64 = 4, WFP_BYTE_BLOB = 12 };

/* FWPM_SESSION0 */
typedef struct WfpSession {
  Guid key;
  WfpName display;
  unsigned flags;
  unsigned wait_ms;
  DWORD process;
  void *sid;
  wchar_t *user;
  BOOL kernel_mode;
} WfpSession;

/* FWPM_SESSION_FLAG_DYNAMIC: everything that was added goes when the session ends */
enum { WFP_SESSION_DYNAMIC = 1 };

/* FWPM_SUBLAYER0 */
typedef struct WfpSubLayer {
  Guid key;
  WfpName display;
  unsigned short flags;
  Guid *provider;
  WfpBlob data;
  unsigned short weight;
} WfpSubLayer;

/* FWPM_FILTER_CONDITION0 */
typedef struct WfpCondition {
  Guid field;
  int match;
  WfpValue value;
} WfpCondition;

enum { WFP_MATCH_EQUAL = 0 };

/* FWPM_FILTER0 */
typedef struct WfpFilter {
  Guid key;
  WfpName display;
  unsigned flags;
  Guid *provider;
  WfpBlob data;
  Guid layer;
  Guid sublayer;
  WfpValue weight;
  unsigned condition_count;
  WfpCondition *conditions;

  struct {
    unsigned type;
    Guid callout;
  } action;

  union {
    u64 context;
    Guid context_key;
  };

  Guid *reserved;
  u64 id;
  WfpValue effective_weight;
} WfpFilter;

/* FWPM_FILTER_FLAG_CLEAR_ACTION_RIGHT: no other rule may override this one */
enum { WFP_FILTER_FINAL = 8 };

/* FWP_ACTION_PERMIT */
enum { WFP_ACTION_PERMIT = 0x1002 };

_Static_assert(sizeof(WfpSession) == 48, "as in fwpmtypes.h");
_Static_assert(sizeof(WfpSubLayer) == 44, "as in fwpmtypes.h");
_Static_assert(sizeof(WfpCondition) == 28, "as in fwpmtypes.h");
_Static_assert(sizeof(WfpFilter) == 152, "as in fwpmtypes.h");

/* FWPM_LAYER_ALE_AUTH_CONNECT_V4: asked before a program may connect over IPv4 */
#define WFP_LAYER_CONNECT_V4                                                                       \
  {                                                                                                \
    0xc38d57d1, 0x05a7, 0x4c33, {                                                                  \
      0x90, 0x4f, 0x7f, 0xbc, 0xee, 0xe6, 0x0e, 0x82                                               \
    }                                                                                              \
  }

/* FWPM_CONDITION_IP_PROTOCOL */
#define WFP_CONDITION_PROTOCOL                                                                     \
  {                                                                                                \
    0x3971ef2b, 0x623e, 0x4f9a, {                                                                  \
      0x8c, 0xb1, 0x6e, 0x79, 0xb8, 0x06, 0xb9, 0xa7                                               \
    }                                                                                              \
  }

/* FWPM_CONDITION_IP_REMOTE_PORT */
#define WFP_CONDITION_REMOTE_PORT                                                                  \
  {                                                                                                \
    0xc35a604d, 0xd22b, 0x4e1a, {                                                                  \
      0x91, 0xb4, 0x68, 0xf6, 0x74, 0xee, 0x67, 0x4b                                               \
    }                                                                                              \
  }

/* FWPM_CONDITION_ALE_APP_ID */
#define WFP_CONDITION_PROGRAM                                                                      \
  {                                                                                                \
    0xd78e1e87, 0x8644, 0x4ea5, {                                                                  \
      0x94, 0x37, 0xd8, 0x09, 0xec, 0xef, 0xc9, 0x71                                               \
    }                                                                                              \
  }
