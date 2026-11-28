#ifndef ANCHOR_SCENARIO_H
#define ANCHOR_SCENARIO_H

#include "anchor/models.h"
#include "anchor/json_io.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AnchorScenarioPlayer AnchorScenarioPlayer;

typedef void (*AnchorTickCb)(const AnchorSiteState *state, const AnchorAlert *new_alerts,
                             size_t n_new, void *userdata);
typedef void (*AnchorEndedCb)(const char *scenario_id, void *userdata);

AnchorScenarioPlayer *anchor_scenario_create(const char *data_root, const AnchorAoi *aoi);
void anchor_scenario_destroy(AnchorScenarioPlayer *p);

int anchor_scenario_set_aoi(AnchorScenarioPlayer *p, const AnchorAoi *aoi);
int anchor_scenario_load(AnchorScenarioPlayer *p, const char *id);
int anchor_scenario_start(AnchorScenarioPlayer *p);
void anchor_scenario_stop(AnchorScenarioPlayer *p);
void anchor_scenario_on_timer(AnchorScenarioPlayer *p);
void anchor_scenario_set_speed(AnchorScenarioPlayer *p, int speed); /* 1..4 */
int anchor_scenario_speed(const AnchorScenarioPlayer *p);

const AnchorSiteState *anchor_scenario_state(const AnchorScenarioPlayer *p);
const char *anchor_scenario_current_id(const AnchorScenarioPlayer *p);
int anchor_scenario_is_running(const AnchorScenarioPlayer *p);
const char *anchor_scenario_data_root(const AnchorScenarioPlayer *p);

void anchor_scenario_set_callbacks(AnchorScenarioPlayer *p, AnchorTickCb on_tick,
                                   AnchorEndedCb on_ended, void *userdata);

int anchor_scenario_list(const AnchorScenarioPlayer *p, AnchorScenarioInfo *out, size_t max_n,
                         size_t *n_out);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_SCENARIO_H */
