#include "anchor/fusion.h"
#include "anchor/geo.h"
#include "anchor/rules.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect_true(const char *name, int cond) {
  if (!cond) {
    printf("FAIL %s\n", name);
    failures++;
  } else {
    printf("OK   %s\n", name);
  }
}

extern int test_geo(void);

static void fill_healthy_gnss(AnchorTick *t) {
  memset(t, 0, sizeof(*t));
  t->n_gnss = 3;
  strcpy(t->gnss[0].receiver_id, "rx-north-breakwater");
  t->gnss[0].lat = 54.41; t->gnss[0].lon = 18.72;
  t->gnss[0].fix_status = 3; t->gnss[0].cn0_avg_dbhz = 40;
  t->gnss[0].osnma_status = ANCHOR_OSNMA_AUTHENTICATED;
  strcpy(t->gnss[1].receiver_id, "rx-vts-tower");
  t->gnss[1].lat = 54.39; t->gnss[1].lon = 18.68;
  t->gnss[1].fix_status = 3; t->gnss[1].cn0_avg_dbhz = 41;
  t->gnss[1].osnma_status = ANCHOR_OSNMA_AUTHENTICATED;
  strcpy(t->gnss[2].receiver_id, "rx-inner-basin");
  t->gnss[2].lat = 54.38; t->gnss[2].lon = 18.66;
  t->gnss[2].fix_status = 3; t->gnss[2].cn0_avg_dbhz = 39;
  t->gnss[2].osnma_status = ANCHOR_OSNMA_AUTHENTICATED;
}

int main(void) {
  AnchorAoi aoi;
  AnchorTick tick;
  AnchorAlert alert;
  AnchorFusion *fusion;
  AnchorFusionResult fr;

  failures += test_geo();

  memset(&aoi, 0, sizeof(aoi));
  aoi.n_receivers = 3;
  strcpy(aoi.receivers[0].id, "rx-north-breakwater");
  aoi.receivers[0].lat = 54.41; aoi.receivers[0].lon = 18.72;
  strcpy(aoi.receivers[1].id, "rx-vts-tower");
  aoi.receivers[1].lat = 54.39; aoi.receivers[1].lon = 18.68;
  strcpy(aoi.receivers[2].id, "rx-inner-basin");
  aoi.receivers[2].lat = 54.38; aoi.receivers[2].lon = 18.66;

  fill_healthy_gnss(&tick);
  tick.gnss[0].cn0_avg_dbhz = 18;
  tick.gnss[0].fix_status = 0;
  tick.gnss[1].cn0_avg_dbhz = 17;
  tick.gnss[1].fix_status = 0;
  tick.gnss[2].cn0_avg_dbhz = 20;
  tick.gnss[2].fix_status = 0;
  expect_true("jamming detected", anchor_rules_eval_jamming(&tick, &alert) == 1);
  expect_true("jamming code", alert.code == ANCHOR_ALERT_JAMMING);

  fill_healthy_gnss(&tick);
  tick.gnss[0].osnma_status = ANCHOR_OSNMA_FAILED;
  tick.gnss[0].lat = 54.415;
  tick.gnss[0].lon = 18.73;
  tick.gnss[0].pvt_jump_m = 200;
  tick.gnss[1].osnma_status = ANCHOR_OSNMA_FAILED;
  tick.gnss[1].lat = 54.395;
  tick.gnss[1].lon = 18.69;
  tick.gnss[1].pvt_jump_m = 180;
  expect_true("spoofing detected", anchor_rules_eval_spoofing(&tick, &aoi, &alert) == 1);

  fill_healthy_gnss(&tick);
  tick.n_ais = 1;
  strcpy(tick.ais[0].mmsi, "261000999");
  tick.ais[0].lat = 54.42;
  tick.ais[0].lon = 18.74;
  tick.n_sar = 1;
  tick.sar[0].lat = 54.405;
  tick.sar[0].lon = 18.71;
  {
    AnchorAlert outs[8];
    size_t n = anchor_rules_match_ais_sar(&tick, outs, 8);
    expect_true("ais spoof match", n >= 1 && outs[0].code == ANCHOR_ALERT_AIS_SPOOF);
  }

  fusion = anchor_fusion_create(&aoi);
  fill_healthy_gnss(&tick);
  fr = anchor_fusion_evaluate(fusion, &tick, 0, "test");
  expect_true("healthy trust high", fr.trust_score >= 90);
  anchor_fusion_destroy(fusion);

  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("All tests passed\n");
  return 0;
}
