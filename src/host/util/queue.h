/* SPDX-License-Identifier: MIT
 *
 * A queue between two threads, without a lock: exactly one thread pushes and exactly one other
 * thread pops. Locks are avoided on purpose. Windows CE always runs the more important thread, so
 * a thread that waits for a lock could keep the one that holds it from ever running.
 */
#pragma once

enum { QUEUE_CAPACITY = 256 };

typedef struct Queue {
  void *volatile items[QUEUE_CAPACITY];
  volatile unsigned pushed; /* so far; written by the pushing thread only */
  volatile unsigned popped; /* so far; written by the popping thread only */
} Queue;

/* Returns 0 when the queue is full; the item stays the caller's then. */
static inline int queue_push(Queue *queue, void *item) {
  unsigned pushed = queue->pushed;
  if (pushed - __atomic_load_n(&queue->popped, __ATOMIC_ACQUIRE) >= QUEUE_CAPACITY) {
    return 0;
  }
  queue->items[pushed % QUEUE_CAPACITY] = item;
  __atomic_store_n(&queue->pushed, pushed + 1, __ATOMIC_RELEASE);
  return 1;
}

/* Returns 0 when the queue is empty. */
static inline void *queue_pop(Queue *queue) {
  unsigned popped = queue->popped;
  if (popped == __atomic_load_n(&queue->pushed, __ATOMIC_ACQUIRE)) {
    return 0;
  }
  void *item = queue->items[popped % QUEUE_CAPACITY];
  __atomic_store_n(&queue->popped, popped + 1, __ATOMIC_RELEASE);
  return item;
}
