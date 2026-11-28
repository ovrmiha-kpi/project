#ifndef ANCHOR_ALERT_BUS_H
#define ANCHOR_ALERT_BUS_H

#include "anchor/models.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AnchorAlertBus AnchorAlertBus;
typedef void (*AnchorAlertCb)(const AnchorAlert *a, void *userdata);

AnchorAlertBus *anchor_alert_bus_create(size_t capacity);
void anchor_alert_bus_destroy(AnchorAlertBus *b);
void anchor_alert_bus_publish(AnchorAlertBus *b, const AnchorAlert *a);
void anchor_alert_bus_subscribe(AnchorAlertBus *b, AnchorAlertCb cb, void *userdata);
size_t anchor_alert_bus_recent(const AnchorAlertBus *b, AnchorAlert *out, size_t max_n);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_ALERT_BUS_H */
