#include "anchor/alert_bus.h"

#include <stdlib.h>
#include <string.h>

struct AnchorAlertBus {
  AnchorAlert *ring;
  size_t capacity;
  size_t head;
  size_t count;
  AnchorAlertCb cb;
  void *userdata;
};

AnchorAlertBus *anchor_alert_bus_create(size_t capacity) {
  AnchorAlertBus *b;
  if (capacity == 0) capacity = 64;
  b = (AnchorAlertBus *)calloc(1, sizeof(AnchorAlertBus));
  if (!b) return NULL;
  b->ring = (AnchorAlert *)calloc(capacity, sizeof(AnchorAlert));
  if (!b->ring) {
    free(b);
    return NULL;
  }
  b->capacity = capacity;
  return b;
}

void anchor_alert_bus_destroy(AnchorAlertBus *b) {
  if (!b) return;
  free(b->ring);
  free(b);
}

void anchor_alert_bus_publish(AnchorAlertBus *b, const AnchorAlert *a) {
  if (!b || !a) return;
  b->ring[b->head] = *a;
  b->head = (b->head + 1) % b->capacity;
  if (b->count < b->capacity) b->count++;
  if (b->cb) b->cb(a, b->userdata);
}

void anchor_alert_bus_subscribe(AnchorAlertBus *b, AnchorAlertCb cb, void *userdata) {
  if (!b) return;
  b->cb = cb;
  b->userdata = userdata;
}

size_t anchor_alert_bus_recent(const AnchorAlertBus *b, AnchorAlert *out, size_t max_n) {
  size_t i;
  size_t n;
  size_t start;
  if (!b || !out || max_n == 0 || b->count == 0) return 0;
  n = b->count < max_n ? b->count : max_n;
  start = (b->head + b->capacity - n) % b->capacity;
  for (i = 0; i < n; i++) {
    out[i] = b->ring[(start + i) % b->capacity];
  }
  return n;
}
