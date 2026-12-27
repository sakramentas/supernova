// SPDX-License-Identifier: MIT
// linkedom reports mutations before the next frame. Keep only the last value of each leaf.
// A structural change supersedes the transaction, including changes to newly added nodes.
const MAX_LEAVES = 128;
const leaves = new Set();
const positions = new Map();
let structure = false;

export const changes = {
  added: [],
  get dirty() {
    return structure || leaves.size !== 0 || positions.size !== 0;
  },
  set dirty(value) {
    structure = value;
    leaves.clear();
    positions.clear();
  },
  child(node, parent) {
    if (structure) return;
    const target = parent || node.parentNode;
    if (node.nodeType !== 3 || !target || leaves.size >= MAX_LEAVES) {
      changes.dirty = true;
    } else {
      leaves.add(target);
    }
  },
  style(element, name, left, top) {
    if (structure) return;
    if ((name !== 'left' && name !== 'top') || positions.size >= MAX_LEAVES) {
      changes.dirty = true;
    } else if (!positions.has(element)) {
      positions.set(element, [left, top]);
    }
  },
  take() {
    const updates =
      structure || (leaves.size && positions.size)
        ? null
        : positions.size
          ? { moves: [...positions] }
          : { leaves: [...leaves] };
    changes.dirty = false;
    return updates;
  },
};

globalThis.__change = changes;

export const markChanged = () => {
  changes.dirty = true;
};
