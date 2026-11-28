#include "anchor/fusion.h"

#include "anchor/ops.h"
#include "anchor/rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct AnchorFusion {
  AnchorAoi aoi;
  unsigned alert_seq;
};

AnchorFusion *anchor_fusion_create(const AnchorAoi *aoi) {
  AnchorFusion *f = (AnchorFusion *)calloc(1, sizeof(AnchorFusion));
  if (!f) return NULL;
  if (aoi) f->aoi = *aoi;
  f->alert_seq = 1;
  return f;
}

void anchor_fusion_destroy(AnchorFusion *f) { free(f); }

static void stamp_alert(AnchorFusion *f, AnchorAlert *a, int t, const char *scenario_id) {
  snprintf(a->alert_id, sizeof(a->alert_id), "alrt-%s-%04u", scenario_id ? scenario_id : "x",
           f->alert_seq++);
  snprintf(a->ts, sizeof(a->ts), "t+%d", t);
}

static void copy_ops(AnchorFusionResult *res, const AnchorOpsAssessment *ops) {
  size_t i;
  res->interference_active = ops->fix.active;
  res->interference_lat = ops->fix.lat;
  res->interference_lon = ops->fix.lon;
  res->interference_radius_m = ops->fix.radius_m;
  res->median_agc = ops->fix.median_agc;
  snprintf(res->interference_method, sizeof(res->interference_method), "%s", ops->fix.method);
  res->n_risk = ops->n_risk;
  for (i = 0; i < ops->n_risk && i < 16; i++) {
    snprintf(res->risk_mmsi[i], sizeof(res->risk_mmsi[i]), "%s", ops->risk[i].mmsi);
    snprintf(res->risk_name[i], sizeof(res->risk_name[i]), "%s", ops->risk[i].name);
    snprintf(res->risk_reason[i], sizeof(res->risk_reason[i]), "%s", ops->risk[i].reason);
  }
  res->n_playbook = ops->n_playbook;
  for (i = 0; i < ops->n_playbook && i < 8; i++) {
    snprintf(res->playbook[i], sizeof(res->playbook[i]), "%s", ops->playbook[i]);
  }
  snprintf(res->doctrine_refs, sizeof(res->doctrine_refs), "%s", ops->doctrine_refs);
}

AnchorFusionResult anchor_fusion_evaluate(AnchorFusion *f, const AnchorTick *tick, int t,
                                         const char *scenario_id) {
  AnchorFusionResult res;
  AnchorAlert tmp;
  AnchorAlert match_buf[ANCHOR_MAX_ALERTS];
  AnchorOpsAssessment ops;
  size_t n_match;
  size_t i;

  memset(&res, 0, sizeof(res));
  if (!f || !tick) {
    res.trust_score = 100;
    return res;
  }

  if (anchor_rules_eval_jamming(tick, &tmp)) {
    stamp_alert(f, &tmp, t, scenario_id);
    if (res.n_alerts < ANCHOR_MAX_ALERTS) res.alerts[res.n_alerts++] = tmp;
  }
  if (anchor_rules_eval_spoofing(tick, &f->aoi, &tmp)) {
    stamp_alert(f, &tmp, t, scenario_id);
    if (res.n_alerts < ANCHOR_MAX_ALERTS) res.alerts[res.n_alerts++] = tmp;
  }

  n_match = anchor_rules_match_ais_sar(tick, match_buf, ANCHOR_MAX_ALERTS);
  for (i = 0; i < n_match && res.n_alerts < ANCHOR_MAX_ALERTS; i++) {
    stamp_alert(f, &match_buf[i], t, scenario_id);
    res.alerts[res.n_alerts++] = match_buf[i];
  }

  res.trust_score = anchor_rules_trust_score(res.alerts, res.n_alerts);
  anchor_ops_assess(tick, &f->aoi, res.alerts, res.n_alerts, &ops);
  copy_ops(&res, &ops);
  return res;
}
