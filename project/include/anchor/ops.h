#ifndef ANCHOR_OPS_H
#define ANCHOR_OPS_H

#include "anchor/models.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ANCHOR_MAX_PLAYBOOK 8
#define ANCHOR_MAX_RISK_VESSELS 16

typedef struct {
  int active;
  double lat;
  double lon;
  double radius_m;
  double median_cn0;
  double median_agc;
  char method[64];
} AnchorInterferenceFix;

typedef struct {
  char mmsi[16];
  char name[64];
  char reason[64];
  double lat;
  double lon;
} AnchorRiskVessel;

typedef struct {
  AnchorInterferenceFix fix;
  size_t n_risk;
  AnchorRiskVessel risk[ANCHOR_MAX_RISK_VESSELS];
  size_t n_playbook;
  char playbook[ANCHOR_MAX_PLAYBOOK][ANCHOR_ACTION_LEN];
  char doctrine_refs[256];
} AnchorOpsAssessment;

/* Weighted localization from CN0 drop at surveyed receivers (lower CN0 => closer). */
int anchor_ops_localize(const AnchorTick *tick, const AnchorAoi *aoi, AnchorInterferenceFix *out);

void anchor_ops_assess(const AnchorTick *tick, const AnchorAoi *aoi, const AnchorAlert *alerts,
                       size_t n_alerts, AnchorOpsAssessment *out);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_OPS_H */
