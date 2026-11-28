#include "anchor/rules.h"

#include "anchor/geo.h"

#include <stdio.h>
#include <string.h>

static double median_cn0(const AnchorTick *tick) {
  double vals[ANCHOR_MAX_GNSS];
  size_t n = tick->n_gnss;
  size_t i, j;
  if (n == 0) return 0.0;
  if (n > ANCHOR_MAX_GNSS) n = ANCHOR_MAX_GNSS;
  for (i = 0; i < n; i++) vals[i] = tick->gnss[i].cn0_avg_dbhz;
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

static void fill_base(AnchorAlert *a, AnchorAlertCode code, AnchorSeverity sev, const char *title,
                      double lat, double lon) {
  memset(a, 0, sizeof(*a));
  a->code = code;
  a->severity = sev;
  snprintf(a->title, sizeof(a->title), "%s", title);
  a->lat = lat;
  a->lon = lon;
  a->evidence_nearest_sar_m = -1.0;
  a->confidence = 0.85;
}

static double median_agc(const AnchorTick *tick) {
  double vals[ANCHOR_MAX_GNSS];
  size_t n = tick->n_gnss;
  size_t i, j;
  if (n == 0) return 0.0;
  if (n > ANCHOR_MAX_GNSS) n = ANCHOR_MAX_GNSS;
  for (i = 0; i < n; i++) vals[i] = tick->gnss[i].agc_db;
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

int anchor_rules_eval_jamming(const AnchorTick *tick, AnchorAlert *out) {
  size_t i;
  int lost = 0;
  double med;
  double agc;
  if (!tick || !out || tick->n_gnss == 0) return 0;
  med = median_cn0(tick);
  agc = median_agc(tick);
  for (i = 0; i < tick->n_gnss; i++) {
    if (tick->gnss[i].fix_status == 0) lost++;
  }
  /* Literature: jamming => C/N0 drop AND AGC drop (strong RFI). */
  if (med < (double)ANCHOR_CN0_JAM_DBHZ && lost >= 2 && (agc <= 0.0 || agc < 32.0)) {
    fill_base(out, ANCHOR_ALERT_JAMMING, ANCHOR_SEV_HIGH, "GNSS jamming detected",
              tick->gnss[0].lat, tick->gnss[0].lon);
    snprintf(out->summary, sizeof(out->summary),
             "Median C/N0=%.1f dB-Hz and AGC=%.1f dB collapsed; %d receivers lost fix.", med, agc,
             lost);
    out->evidence_median_cn0 = med;
    snprintf(out->recommended[0], ANCHOR_ACTION_LEN,
             "Declare GNSS-degraded mode; switch to radar/visual navigation");
    snprintf(out->recommended[1], ANCHOR_ACTION_LEN, "Notify VTS supervisor and national RFI desk");
    out->n_recommended = 2;
    out->confidence = 0.92;
    return 1;
  }
  return 0;
}

int anchor_rules_eval_spoofing(const AnchorTick *tick, const AnchorAoi *aoi, AnchorAlert *out) {
  size_t i, r;
  int osnma_fail = 0;
  int jumps = 0;
  double lat = 0, lon = 0;
  if (!tick || !aoi || !out || tick->n_gnss == 0) return 0;

  for (i = 0; i < tick->n_gnss; i++) {
    const AnchorGnssSample *g = &tick->gnss[i];
    lat = g->lat;
    lon = g->lon;
    if (g->osnma_status == ANCHOR_OSNMA_FAILED ||
        g->osnma_status == ANCHOR_OSNMA_UNAUTHENTICATED) {
      osnma_fail++;
    }
    for (r = 0; r < aoi->n_receivers; r++) {
      if (strcmp(aoi->receivers[r].id, g->receiver_id) == 0) {
        double d = anchor_haversine_m(g->lat, g->lon, aoi->receivers[r].lat, aoi->receivers[r].lon);
        if (d > (double)ANCHOR_RX_JUMP_M || g->pvt_jump_m > (double)ANCHOR_RX_JUMP_M) {
          jumps++;
        }
        break;
      }
    }
  }

  if ((osnma_fail >= 1 && jumps >= 1) || jumps >= 2) {
    fill_base(out, ANCHOR_ALERT_SPOOFING_SIGNAL, ANCHOR_SEV_CRITICAL,
              "Galileo spoofing suspected", lat, lon);
    snprintf(out->summary, sizeof(out->summary),
             "OSNMA failures=%d, surveyed PVT jumps=%d. Navigation data may be forged.",
             osnma_fail, jumps);
    out->evidence_osnma_failed = osnma_fail > 0 ? 1 : 0;
    out->evidence_median_cn0 = median_cn0(tick);
    snprintf(out->recommended[0], ANCHOR_ACTION_LEN, "Distrust GNSS PVT; freeze last trusted fix");
    snprintf(out->recommended[1], ANCHOR_ACTION_LEN, "Escalate to cyber / VTS desk");
    out->n_recommended = 2;
    out->confidence = 0.92;
    return 1;
  }
  return 0;
}

size_t anchor_rules_match_ais_sar(const AnchorTick *tick, AnchorAlert *out_alerts, size_t max_out) {
  size_t n_out = 0;
  size_t i, k;
  double sar_lats[ANCHOR_MAX_SAR];
  double sar_lons[ANCHOR_MAX_SAR];
  double ais_lats[ANCHOR_MAX_AIS];
  double ais_lons[ANCHOR_MAX_AIS];

  if (!tick || !out_alerts || max_out == 0) return 0;

  for (i = 0; i < tick->n_sar && i < ANCHOR_MAX_SAR; i++) {
    sar_lats[i] = tick->sar[i].lat;
    sar_lons[i] = tick->sar[i].lon;
  }
  for (i = 0; i < tick->n_ais && i < ANCHOR_MAX_AIS; i++) {
    ais_lats[i] = tick->ais[i].lat;
    ais_lons[i] = tick->ais[i].lon;
  }

  for (i = 0; i < tick->n_ais && n_out < max_out; i++) {
    double dist = -1.0;
    int idx = anchor_nearest(tick->ais[i].lat, tick->ais[i].lon, sar_lats, sar_lons,
                             (int)tick->n_sar, &dist);
    if (tick->n_sar == 0 || idx < 0 || dist > (double)ANCHOR_MATCH_RADIUS_M) {
      AnchorAlert *a = &out_alerts[n_out++];
      fill_base(a, ANCHOR_ALERT_AIS_SPOOF, ANCHOR_SEV_CRITICAL,
                "AIS track not corroborated by Sentinel-1", tick->ais[i].lat, tick->ais[i].lon);
      snprintf(a->evidence_mmsi, sizeof(a->evidence_mmsi), "%s", tick->ais[i].mmsi);
      a->evidence_nearest_sar_m = dist;
      snprintf(a->summary, sizeof(a->summary),
               "MMSI %s (%s) has no SAR detection within %d m (nearest=%.0f m).",
               tick->ais[i].mmsi, tick->ais[i].name, ANCHOR_MATCH_RADIUS_M, dist);
      snprintf(a->recommended[0], ANCHOR_ACTION_LEN, "Mark MMSI %s as untrusted",
               tick->ais[i].mmsi);
      snprintf(a->recommended[1], ANCHOR_ACTION_LEN, "Request visual / coastal radar confirmation");
      snprintf(a->recommended[2], ANCHOR_ACTION_LEN, "Notify VTS supervisor");
      a->n_recommended = 3;
      a->confidence = 0.88;
    }
  }

  for (i = 0; i < tick->n_sar && n_out < max_out; i++) {
    double dist = -1.0;
    int idx = anchor_nearest(tick->sar[i].lat, tick->sar[i].lon, ais_lats, ais_lons,
                             (int)tick->n_ais, &dist);
    if (tick->n_ais == 0 || idx < 0 || dist > (double)ANCHOR_MATCH_RADIUS_M) {
      /* Avoid duplicate dark alerts for same detection if already listed */
      int dup = 0;
      for (k = 0; k < n_out; k++) {
        if (out_alerts[k].code == ANCHOR_ALERT_SAR_DARK &&
            anchor_haversine_m(out_alerts[k].lat, out_alerts[k].lon, tick->sar[i].lat,
                               tick->sar[i].lon) < 30.0) {
          dup = 1;
          break;
        }
      }
      if (dup) continue;
      AnchorAlert *a = &out_alerts[n_out++];
      fill_base(a, ANCHOR_ALERT_SAR_DARK, ANCHOR_SEV_MEDIUM, "SAR detection without AIS",
                tick->sar[i].lat, tick->sar[i].lon);
      a->evidence_nearest_sar_m = 0.0;
      snprintf(a->summary, sizeof(a->summary),
               "Sentinel-1 detection %s has no AIS match within %d m (nearest=%.0f m).",
               tick->sar[i].detection_id, ANCHOR_MATCH_RADIUS_M, dist);
      snprintf(a->recommended[0], ANCHOR_ACTION_LEN, "Monitor as possible dark vessel");
      snprintf(a->recommended[1], ANCHOR_ACTION_LEN, "Correlate with coastal radar if available");
      a->n_recommended = 2;
      a->confidence = 0.7;
    }
  }

  return n_out;
}

int anchor_rules_trust_score(const AnchorAlert *alerts, size_t n) {
  int score = 100;
  size_t i;
  for (i = 0; i < n; i++) {
    switch (alerts[i].code) {
      case ANCHOR_ALERT_JAMMING:
        score -= 25;
        break;
      case ANCHOR_ALERT_SPOOFING_SIGNAL:
        score -= 40;
        break;
      case ANCHOR_ALERT_AIS_SPOOF:
        score -= 35;
        break;
      case ANCHOR_ALERT_SAR_DARK:
        score -= 10;
        break;
      case ANCHOR_ALERT_INTEGRITY_DEGRADED:
        score -= 15;
        break;
      default:
        break;
    }
  }
  if (score < 0) score = 0;
  if (score > 100) score = 100;
  return score;
}
