#include "anchor/ops.h"

#include "anchor/geo.h"

#include <stdio.h>
#include <string.h>

static double median_of(double *vals, size_t n) {
  size_t i, j;
  if (n == 0) return 0.0;
  for (i = 1; i < n; i++) {
    double key = vals[i];
    j = i;
    while (j > 0 && vals[j - 1] > key) {
      vals[j] = vals[j - 1];
      j--;
    }
    vals[j] = key;
  }
  if (n % 2 == 1) return vals[n / 2];
  return 0.5 * (vals[n / 2 - 1] + vals[n / 2]);
}

int anchor_ops_localize(const AnchorTick *tick, const AnchorAoi *aoi, AnchorInterferenceFix *out) {
  size_t i, r;
  double wsum = 0.0;
  double lat = 0.0, lon = 0.0;
  double cn0s[ANCHOR_MAX_GNSS];
  double agcs[ANCHOR_MAX_GNSS];
  size_t n_m = 0;
  const double nominal_cn0 = 40.0;

  if (!tick || !aoi || !out || tick->n_gnss == 0) return 0;
  memset(out, 0, sizeof(*out));

  for (i = 0; i < tick->n_gnss; i++) {
    const AnchorGnssSample *g = &tick->gnss[i];
    double w;
    double rx_lat = g->lat, rx_lon = g->lon;
    cn0s[n_m] = g->cn0_avg_dbhz;
    agcs[n_m] = g->agc_db;
    n_m++;
    for (r = 0; r < aoi->n_receivers; r++) {
      if (strcmp(aoi->receivers[r].id, g->receiver_id) == 0) {
        rx_lat = aoi->receivers[r].lat;
        rx_lon = aoi->receivers[r].lon;
        break;
      }
    }
    w = nominal_cn0 - g->cn0_avg_dbhz;
    if (w < 0) w = 0;
    /* stronger weight if AGC also collapsed */
    if (g->agc_db > 0 && g->agc_db < 30.0) w += (30.0 - g->agc_db) * 0.5;
    if (w <= 0.1) continue;
    lat += w * rx_lat;
    lon += w * rx_lon;
    wsum += w;
  }

  out->median_cn0 = median_of(cn0s, n_m);
  out->median_agc = median_of(agcs, n_m);

  if (wsum < 1.0) return 0;
  out->active = 1;
  out->lat = lat / wsum;
  out->lon = lon / wsum;
  /* radius heuristic: deeper CN0 collapse => larger denied zone */
  out->radius_m = 800.0 + (nominal_cn0 - out->median_cn0) * 120.0;
  if (out->radius_m > 8000.0) out->radius_m = 8000.0;
  if (out->radius_m < 500.0) out->radius_m = 500.0;
  snprintf(out->method, sizeof(out->method), "CN0/AGC-weighted multilateration");
  return 1;
}

static void add_playbook(AnchorOpsAssessment *o, const char *step) {
  if (!o || !step || o->n_playbook >= ANCHOR_MAX_PLAYBOOK) return;
  snprintf(o->playbook[o->n_playbook], ANCHOR_ACTION_LEN, "%s", step);
  o->n_playbook++;
}

static void add_risk(AnchorOpsAssessment *o, const char *mmsi, const char *name, const char *reason,
                     double lat, double lon) {
  size_t i;
  if (!o || o->n_risk >= ANCHOR_MAX_RISK_VESSELS) return;
  for (i = 0; i < o->n_risk; i++) {
    if (strcmp(o->risk[i].mmsi, mmsi) == 0) return;
  }
  snprintf(o->risk[o->n_risk].mmsi, sizeof(o->risk[o->n_risk].mmsi), "%s", mmsi ? mmsi : "");
  snprintf(o->risk[o->n_risk].name, sizeof(o->risk[o->n_risk].name), "%s", name ? name : "");
  snprintf(o->risk[o->n_risk].reason, sizeof(o->risk[o->n_risk].reason), "%s", reason ? reason : "");
  o->risk[o->n_risk].lat = lat;
  o->risk[o->n_risk].lon = lon;
  o->n_risk++;
}

void anchor_ops_assess(const AnchorTick *tick, const AnchorAoi *aoi, const AnchorAlert *alerts,
                       size_t n_alerts, AnchorOpsAssessment *out) {
  size_t i;
  int has_jam = 0, has_spoof = 0, has_ais = 0;

  memset(out, 0, sizeof(*out));
  if (!tick || !aoi) return;

  for (i = 0; i < n_alerts; i++) {
    if (alerts[i].code == ANCHOR_ALERT_JAMMING) has_jam = 1;
    if (alerts[i].code == ANCHOR_ALERT_SPOOFING_SIGNAL) has_spoof = 1;
    if (alerts[i].code == ANCHOR_ALERT_AIS_SPOOF) {
      const char *nm = "";
      size_t k;
      has_ais = 1;
      for (k = 0; k < tick->n_ais; k++) {
        if (strcmp(tick->ais[k].mmsi, alerts[i].evidence_mmsi) == 0) {
          nm = tick->ais[k].name;
          break;
        }
      }
      add_risk(out, alerts[i].evidence_mmsi, nm, "AIS not corroborated by Sentinel-1", alerts[i].lat,
               alerts[i].lon);
    }
  }

  if (has_jam || has_spoof) {
    anchor_ops_localize(tick, aoi, &out->fix);
  }

  /* vessels inside estimated interference zone */
  if (out->fix.active) {
    for (i = 0; i < tick->n_ais; i++) {
      double d = anchor_haversine_m(tick->ais[i].lat, tick->ais[i].lon, out->fix.lat, out->fix.lon);
      if (d <= out->fix.radius_m) {
        add_risk(out, tick->ais[i].mmsi, tick->ais[i].name, "Inside estimated RFI zone",
                 tick->ais[i].lat, tick->ais[i].lon);
      }
      if (strcmp(tick->ais[i].role, "ghost") == 0 || strcmp(tick->ais[i].role, "spoofed") == 0) {
        add_risk(out, tick->ais[i].mmsi, tick->ais[i].name, "Untrusted AIS role", tick->ais[i].lat,
                 tick->ais[i].lon);
      }
    }
  } else {
    for (i = 0; i < tick->n_ais; i++) {
      if (strcmp(tick->ais[i].role, "ghost") == 0 || strcmp(tick->ais[i].role, "spoofed") == 0) {
        add_risk(out, tick->ais[i].mmsi, tick->ais[i].name, "Untrusted AIS role", tick->ais[i].lat,
                 tick->ais[i].lon);
      }
    }
  }

  /* Doctrine-aligned playbook (MGN 719 / ANFR / CASSINI recovery) */
  snprintf(out->doctrine_refs, sizeof(out->doctrine_refs),
           "UK MGN 719; ANFR/DGITM GNSS interference guide; CASSINI Ch.1 contingency drill; EUSPA OSNMA");

  if (has_jam || has_spoof || has_ais) {
    add_playbook(out, "Declare GNSS-degraded mode for the VTS sector");
    add_playbook(out, "Cross-check traffic with coastal radar and visual/optronic ID");
  }
  if (has_jam) {
    add_playbook(out, "Instruct vessels: do not rely solely on GNSS/AIS for navigation");
    add_playbook(out, "Prefer radar plots for collision avoidance while RFI persists");
  }
  if (has_spoof || has_ais) {
    add_playbook(out, "Mark affected MMSI tracks as untrusted in the traffic picture");
    add_playbook(out, "Freeze last authenticated Galileo/OSNMA fix where available");
  }
  if (has_jam || has_spoof || has_ais) {
    add_playbook(out, "File interference incident report to national authority / coast guard");
    add_playbook(out, "Log recovery actions and schedule post-incident review");
  }
}
