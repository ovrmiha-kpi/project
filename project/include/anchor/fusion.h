#ifndef ANCHOR_FUSION_H
#define ANCHOR_FUSION_H

#include "anchor/models.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AnchorFusion AnchorFusion;

AnchorFusion *anchor_fusion_create(const AnchorAoi *aoi);
void anchor_fusion_destroy(AnchorFusion *f);
AnchorFusionResult anchor_fusion_evaluate(AnchorFusion *f, const AnchorTick *tick, int t,
                                         const char *scenario_id);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_FUSION_H */
