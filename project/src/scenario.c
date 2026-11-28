#include "anchor/scenario.h"

#include "anchor/fusion.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct AnchorScenarioPlayer {
  char data_root[512];
  AnchorAoi aoi;
  AnchorFusion *fusion;
  AnchorScenarioData data;
  AnchorSiteState state;
  int loaded;
  int speed; /* 1..4 ticks per timer fire */
  AnchorTickCb on_tick;
  AnchorEndedCb on_ended;
  void *userdata;
  char last_alert_keys[ANCHOR_MAX_ALERTS][96];
  size_t n_last_keys;
};

static void make_alert_key(const AnchorAlert *a, char *out, size_t out_sz) {
  snprintf(out, out_sz, "%s|%s|%.4f|%.4f", anchor_alert_code_str(a->code), a->evidence_mmsi, a->lat,
           a->lon);
}

static int alert_seen(AnchorScenarioPlayer *p, const AnchorAlert *a) {
  char key[96];
  size_t i;
  make_alert_key(a, key, sizeof(key));
  for (i = 0; i < p->n_last_keys; i++) {
    if (strcmp(p->last_alert_keys[i], key) == 0) return 1;
  }
  return 0;
}

static void remember_alert(AnchorScenarioPlayer *p, const AnchorAlert *a) {
  if (p->n_last_keys >= ANCHOR_MAX_ALERTS) return;
  make_alert_key(a, p->last_alert_keys[p->n_last_keys], sizeof(p->last_alert_keys[0]));
  p->n_last_keys++;
}

AnchorScenarioPlayer *anchor_scenario_create(const char *data_root, const AnchorAoi *aoi) {
  AnchorScenarioPlayer *p = (AnchorScenarioPlayer *)calloc(1, sizeof(AnchorScenarioPlayer));
  if (!p) return NULL;
  snprintf(p->data_root, sizeof(p->data_root), "%s", data_root ? data_root : "data");
  if (aoi) p->aoi = *aoi;
  p->fusion = anchor_fusion_create(&p->aoi);
  p->state.trust_score = 100;
  p->speed = 1;
  return p;
}

int anchor_scenario_set_aoi(AnchorScenarioPlayer *p, const AnchorAoi *aoi) {
  if (!p || !aoi) return -1;
  anchor_scenario_stop(p);
  p->aoi = *aoi;
  anchor_fusion_destroy(p->fusion);
  p->fusion = anchor_fusion_create(&p->aoi);
  p->loaded = 0;
  memset(&p->state, 0, sizeof(p->state));
  p->state.trust_score = 100;
  p->n_last_keys = 0;
  return 0;
}

void anchor_scenario_set_speed(AnchorScenarioPlayer *p, int speed) {
  if (!p) return;
  if (speed < 1) speed = 1;
  if (speed > 4) speed = 4;
  p->speed = speed;
}

int anchor_scenario_speed(const AnchorScenarioPlayer *p) { return p ? p->speed : 1; }

const char *anchor_scenario_data_root(const AnchorScenarioPlayer *p) {
  return p ? p->data_root : "data";
}

void anchor_scenario_destroy(AnchorScenarioPlayer *p) {
  if (!p) return;
  anchor_scenario_data_free(&p->data);
  anchor_fusion_destroy(p->fusion);
  free(p);
}

void anchor_scenario_set_callbacks(AnchorScenarioPlayer *p, AnchorTickCb on_tick,
                                   AnchorEndedCb on_ended, void *userdata) {
  if (!p) return;
  p->on_tick = on_tick;
  p->on_ended = on_ended;
  p->userdata = userdata;
}

int anchor_scenario_list(const AnchorScenarioPlayer *p, AnchorScenarioInfo *out, size_t max_n,
                         size_t *n_out) {
  char path[640];
  if (!p) return -1;
  snprintf(path, sizeof(path), "%s/scenarios/index.json", p->data_root);
  return anchor_load_scenario_index(path, out, max_n, n_out);
}

int anchor_scenario_load(AnchorScenarioPlayer *p, const char *id) {
  char path[640];
  if (!p || !id) return -1;
  anchor_scenario_stop(p);
  anchor_scenario_data_free(&p->data);
  snprintf(path, sizeof(path), "%s/scenarios/%s.json", p->data_root, id);
  if (anchor_load_scenario(path, &p->data) != 0) return -1;
  memset(&p->state, 0, sizeof(p->state));
  snprintf(p->state.scenario_id, sizeof(p->state.scenario_id), "%s", p->data.scenario_id);
  p->state.duration_s = p->data.duration_s;
  p->state.trust_score = 100;
  p->loaded = 1;
  p->n_last_keys = 0;
  /* recreate fusion to reset alert ids */
  anchor_fusion_destroy(p->fusion);
  p->fusion = anchor_fusion_create(&p->aoi);
  return 0;
}

int anchor_scenario_start(AnchorScenarioPlayer *p) {
  if (!p || !p->loaded) return -1;
  p->state.t = 0;
  p->state.running = 1;
  p->n_last_keys = 0;
  anchor_scenario_on_timer(p);
  return 0;
}

void anchor_scenario_stop(AnchorScenarioPlayer *p) {
  if (!p) return;
  p->state.running = 0;
}

const AnchorSiteState *anchor_scenario_state(const AnchorScenarioPlayer *p) {
  return p ? &p->state : NULL;
}

const char *anchor_scenario_current_id(const AnchorScenarioPlayer *p) {
  return p ? p->state.scenario_id : "";
}

int anchor_scenario_is_running(const AnchorScenarioPlayer *p) {
  return p ? p->state.running : 0;
}

static const AnchorKeyframe *find_frame(const AnchorScenarioData *d, int t) {
  size_t i;
  const AnchorKeyframe *best = NULL;
  for (i = 0; i < d->n_frames; i++) {
    if (d->frames[i].t <= t) best = &d->frames[i];
    if (d->frames[i].t > t) break;
  }
  return best;
}

static void apply_inherit(AnchorScenarioPlayer *p, int t) {
  size_t i;
  AnchorTick composed;
  char sar_path[768];
  const char *sar_rel = NULL;
  int have_inline_sar = 0;

  memset(&composed, 0, sizeof(composed));

  for (i = 0; i < p->data.n_frames; i++) {
    const AnchorKeyframe *kf = &p->data.frames[i];
    if (kf->t > t) break;
    if (kf->has_gnss) {
      composed.n_gnss = kf->tick.n_gnss;
      memcpy(composed.gnss, kf->tick.gnss, sizeof(composed.gnss[0]) * composed.n_gnss);
    }
    if (kf->has_ais) {
      composed.n_ais = kf->tick.n_ais;
      memcpy(composed.ais, kf->tick.ais, sizeof(composed.ais[0]) * composed.n_ais);
    }
    if (kf->has_sar) {
      composed.n_sar = kf->tick.n_sar;
      memcpy(composed.sar, kf->tick.sar, sizeof(composed.sar[0]) * composed.n_sar);
      have_inline_sar = 1;
    }
    if (kf->has_sar_file) sar_rel = kf->sar_file;
  }

  if (!have_inline_sar && sar_rel && sar_rel[0]) {
    size_t n_sar = 0;
    snprintf(sar_path, sizeof(sar_path), "%s/%s", p->data_root, sar_rel);
    if (anchor_load_sar_geojson(sar_path, composed.sar, ANCHOR_MAX_SAR, &n_sar) == 0) {
      composed.n_sar = n_sar;
    }
  }

  p->state.n_gnss = composed.n_gnss;
  memcpy(p->state.gnss, composed.gnss, sizeof(p->state.gnss));
  p->state.n_ais = composed.n_ais;
  memcpy(p->state.ais, composed.ais, sizeof(p->state.ais));
  p->state.n_sar = composed.n_sar;
  memcpy(p->state.sar, composed.sar, sizeof(p->state.sar));
  (void)find_frame;
}

void anchor_scenario_on_timer(AnchorScenarioPlayer *p) {
  AnchorTick tick;
  AnchorFusionResult fr;
  AnchorAlert fresh[ANCHOR_MAX_ALERTS];
  size_t n_fresh = 0;
  size_t i;

  if (!p || !p->loaded || !p->state.running) return;

  apply_inherit(p, p->state.t);

  memset(&tick, 0, sizeof(tick));
  tick.n_gnss = p->state.n_gnss;
  memcpy(tick.gnss, p->state.gnss, sizeof(tick.gnss));
  tick.n_ais = p->state.n_ais;
  memcpy(tick.ais, p->state.ais, sizeof(tick.ais));
  tick.n_sar = p->state.n_sar;
  memcpy(tick.sar, p->state.sar, sizeof(tick.sar));

  fr = anchor_fusion_evaluate(p->fusion, &tick, p->state.t, p->state.scenario_id);
  p->state.trust_score = fr.trust_score;
  p->state.n_alerts = fr.n_alerts;
  memcpy(p->state.alerts, fr.alerts, sizeof(p->state.alerts[0]) * fr.n_alerts);
  p->state.interference_active = fr.interference_active;
  p->state.interference_lat = fr.interference_lat;
  p->state.interference_lon = fr.interference_lon;
  p->state.interference_radius_m = fr.interference_radius_m;
  p->state.median_agc = fr.median_agc;
  snprintf(p->state.interference_method, sizeof(p->state.interference_method), "%s",
           fr.interference_method);
  p->state.n_risk = fr.n_risk;
  memcpy(p->state.risk_mmsi, fr.risk_mmsi, sizeof(p->state.risk_mmsi));
  memcpy(p->state.risk_name, fr.risk_name, sizeof(p->state.risk_name));
  memcpy(p->state.risk_reason, fr.risk_reason, sizeof(p->state.risk_reason));
  p->state.n_playbook = fr.n_playbook;
  memcpy(p->state.playbook, fr.playbook, sizeof(p->state.playbook));
  snprintf(p->state.doctrine_refs, sizeof(p->state.doctrine_refs), "%s", fr.doctrine_refs);

  for (i = 0; i < fr.n_alerts; i++) {
    if (!alert_seen(p, &fr.alerts[i])) {
      remember_alert(p, &fr.alerts[i]);
      fresh[n_fresh++] = fr.alerts[i];
    }
  }

  if (p->on_tick) p->on_tick(&p->state, fresh, n_fresh, p->userdata);

  p->state.t += p->data.tick_s > 0 ? p->data.tick_s : 1;
  if (p->state.t > p->state.duration_s) {
    p->state.running = 0;
    if (p->on_ended) p->on_ended(p->state.scenario_id, p->userdata);
  }
}
