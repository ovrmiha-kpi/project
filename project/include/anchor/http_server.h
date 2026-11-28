#ifndef ANCHOR_HTTP_SERVER_H
#define ANCHOR_HTTP_SERVER_H

#include "anchor/alert_bus.h"
#include "anchor/models.h"
#include "anchor/scenario.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AnchorHttpServer AnchorHttpServer;

AnchorHttpServer *anchor_http_create(const char *web_root, int port, AnchorScenarioPlayer *player,
                                     AnchorAlertBus *bus, const AnchorAoi *aoi);
void anchor_http_destroy(AnchorHttpServer *s);
int anchor_http_poll(AnchorHttpServer *s, int timeout_ms);
void anchor_http_broadcast_tick(AnchorHttpServer *s, const AnchorSiteState *state);
void anchor_http_broadcast_alert(AnchorHttpServer *s, const AnchorAlert *alert);
void anchor_http_broadcast_ended(AnchorHttpServer *s, const char *scenario_id);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_HTTP_SERVER_H */
