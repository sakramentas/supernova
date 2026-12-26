// SPDX-License-Identifier: MIT
//
// Adds members to the classes of the DOM. They cannot be enumerated, as is usual there, and a page
// may replace them: React does that with `value`.

/** members: an object with methods, getters and setters. */
export const defineMembers = (target, members) => {
  for (const name of Object.keys(members)) {
    const descriptor = Object.getOwnPropertyDescriptor(members, name);
    descriptor.enumerable = false;
    Object.defineProperty(target, name, descriptor);
  }
};

/** Properties that are true while the element has an attribute: { property: attribute }. */
export const defineBooleanAttributes = (target, attributes) => {
  for (const [property, attribute] of Object.entries(attributes)) {
    Object.defineProperty(target, property, {
      get() {
        return this.hasAttribute(attribute);
      },
      set(value) {
        this.toggleAttribute(attribute, !!value);
      },
      configurable: true,
    });
  }
};
