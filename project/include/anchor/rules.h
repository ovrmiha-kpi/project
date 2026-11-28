#ifndef ANCHOR_RULES_H
#define ANCHOR_RULES_H

#include "anchor/models.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
  ANCHOR_CN0_JAM_DBHZ = 25,
  ANCHOR_MATCH_RADIUS_M = 500,
  ANCHOR_RX_JUMP_M = 50
};

int anchor_rules_eval_jamming(const AnchorTick *tick, AnchorAlert *out);
int anchor_rules_eval_spoofing(const AnchorTick *tick, const AnchorAoi *aoi, AnchorAlert *out);
size_t anchor_rules_match_ais_sar(const AnchorTick *tick, AnchorAlert *out_alerts, size_t max_out);
int anchor_rules_trust_score(const AnchorAlert *alerts, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_RULES_H */
