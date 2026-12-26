// SPDX-License-Identifier: MIT
//
// What Qt's code generator moc would write for the slots of TileWindow, so that no Qt tools are
// needed to build the program. The format is that of Qt 5.1 (revision 7). It was checked against
// the output of moc-qt5 for the same class.
//
// Based on host.cpp of AYastrebov's sensus-apps (MIT).
#include "host/window/tile_window.h"

// The address of QObject::staticMetaObject in Qt5Core.dll, from our import table
extern "C" const QMetaObject *const
    qobject_meta __asm__("__imp_?staticMetaObject@QObject@@2UQMetaObject@@B");

namespace {

// ---- the names ----

struct Strings {
  QByteArrayData entries[7];
  char class_name[sizeof "TileWindow"];
  char will_change_state[sizeof "will_change_state"];
  char empty[sizeof ""];
  char did_change_state[sizeof "did_change_state"];
  char after_rendering[sizeof "after_rendering"];
  char frame_swapped[sizeof "frame_swapped"];
  char touched[sizeof "touched"];
};

// The places in Strings::entries, by which the table of the slots refers to the names
enum {
  NAME_CLASS,
  NAME_WILL_CHANGE_STATE,
  NAME_EMPTY,
  NAME_DID_CHANGE_STATE,
  NAME_AFTER_RENDERING,
  NAME_FRAME_SWAPPED,
  NAME_TOUCHED,
};

// The offset counts from the entry itself to the text. The reference count -1 marks data that Qt
// must not free.
#define ENTRY(index, member)                                                                       \
  {                                                                                                \
    -1, sizeof(Strings::member) - 1, 0,                                                            \
        __builtin_offsetof(Strings, member) - (index) * (int)sizeof(QByteArrayData)                \
  }

const Strings strings = {
    {
        ENTRY(NAME_CLASS, class_name),
        ENTRY(NAME_WILL_CHANGE_STATE, will_change_state),
        ENTRY(NAME_EMPTY, empty),
        ENTRY(NAME_DID_CHANGE_STATE, did_change_state),
        ENTRY(NAME_AFTER_RENDERING, after_rendering),
        ENTRY(NAME_FRAME_SWAPPED, frame_swapped),
        ENTRY(NAME_TOUCHED, touched),
    },
    "TileWindow",
    "will_change_state",
    "",
    "did_change_state",
    "after_rendering",
    "frame_swapped",
    "touched",
};

// ---- the slots ----

enum Slot { WILL_CHANGE_STATE, DID_CHANGE_STATE, AFTER_RENDERING, FRAME_SWAPPED, TOUCHED, SLOTS };

// QMetaType::Type
enum { TYPE_INT = 2, TYPE_VOID = 43 };

// MethodFlags: AccessPublic and MethodSlot
enum { PUBLIC_SLOT = 0x02 | 0x08 };

// clang-format off
const unsigned method_table[] = {
    7,          // revision of the format
    NAME_CLASS,
    0, 0,       // class infos: how many, and where in this table
    SLOTS, 14,  // methods
    0, 0,       // properties
    0, 0,       // enums
    0, 0,       // constructors
    0,          // flags
    0,          // signals

    // 14: name, number of arguments, where the types are, tag, flags
    NAME_WILL_CHANGE_STATE, 0, 39, NAME_EMPTY, PUBLIC_SLOT,
    NAME_DID_CHANGE_STATE,  0, 40, NAME_EMPTY, PUBLIC_SLOT,
    NAME_AFTER_RENDERING,   0, 41, NAME_EMPTY, PUBLIC_SLOT,
    NAME_FRAME_SWAPPED,     0, 42, NAME_EMPTY, PUBLIC_SLOT,
    NAME_TOUCHED,           3, 43, NAME_EMPTY, PUBLIC_SLOT,

    // 39: the type of the result, the types of the arguments, the names of the arguments
    TYPE_VOID,
    TYPE_VOID,
    TYPE_VOID,
    TYPE_VOID,
    TYPE_VOID, TYPE_INT, TYPE_INT, TYPE_INT, NAME_EMPTY, NAME_EMPTY, NAME_EMPTY,

    0           // the end
};
// clang-format on

// Calls a slot. arguments[0] is for the result, the others point to the values.
void call_slot(QObject *object, QMetaObject::Call call, int id, void **arguments) {
  if (call != QMetaObject::InvokeMetaMethod) {
    return;
  }
  TileWindow *window = static_cast<TileWindow *>(object);
  switch (id) {
  case WILL_CHANGE_STATE:
    window->will_change_state();
    break;
  case DID_CHANGE_STATE:
    window->did_change_state();
    break;
  case AFTER_RENDERING:
    window->after_rendering();
    break;
  case FRAME_SWAPPED:
    window->frame_swapped();
    break;
  case TOUCHED:
    window->touched(*static_cast<int *>(arguments[1]), *static_cast<int *>(arguments[2]),
                    *static_cast<int *>(arguments[3]));
    break;
  }
}

QMetaObject tile_window_meta = {nullptr, &strings, method_table, call_slot, nullptr, nullptr};

} // namespace

const QMetaObject *TileWindow::metaObject() const {
  return &tile_window_meta;
}

int TileWindow::qt_metacall(QMetaObject::Call call, int id, void **arguments) {
  // The base class has slots of its own, which come first in the numbering.
  id = QObject::qt_metacall(call, id, arguments);
  if (id >= 0 && call == QMetaObject::InvokeMetaMethod) {
    if (id < SLOTS) {
      call_slot(this, call, id, arguments);
    }
    id -= SLOTS;
  }
  return id;
}

void TileWindow::init_meta_object() {
  // Not in the initializer above: the address is known only when the program has been loaded, and
  // our start-up (crt/start.c) runs no constructors of global objects.
  tile_window_meta.superdata = qobject_meta;
}
