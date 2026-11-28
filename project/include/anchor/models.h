#ifndef ANCHOR_MODELS_H
#define ANCHOR_MODELS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ANCHOR_MAX_GNSS 8
#define ANCHOR_MAX_AIS 64
#define ANCHOR_MAX_SAR 64
#define ANCHOR_MAX_ALERTS 32
#define ANCHOR_MAX_RECEIVERS 8
#define ANCHOR_MAX_ACTIONS 3
#define ANCHOR_ID_LEN 64
#define ANCHOR_NAME_LEN 128
#define ANCHOR_TS_LEN 32
#define ANCHOR_SUMMARY_LEN 512
#define ANCHOR_ACTION_LEN 128

typedef enum {
  ANCHOR_OSNMA_AUTHENTICATED = 0,
  ANCHOR_OSNMA_UNAUTHENTICATED,
  ANCHOR_OSNMA_UNKNOWN,
  ANCHOR_OSNMA_FAILED
} AnchorOsnmaStatus;

typedef enum {
  ANCHOR_ALERT_JAMMING = 0,
  ANCHOR_ALERT_SPOOFING_SIGNAL,
  ANCHOR_ALERT_AIS_SPOOF,
  ANCHOR_ALERT_SAR_DARK,
  ANCHOR_ALERT_INTEGRITY_DEGRADED,
  ANCHOR_ALERT_CLEAR
} AnchorAlertCode;

typedef enum {
  ANCHOR_SEV_INFO = 0,
  ANCHOR_SEV_MEDIUM,
  ANCHOR_SEV_HIGH,
  ANCHOR_SEV_CRITICAL
} AnchorSeverity;

typedef struct {
  char id[ANCHOR_ID_LEN];
  char role[ANCHOR_NAME_LEN];
  double lat;
  double lon;
  double alt_m;
} AnchorReceiver;

typedef struct {
  char role[64];
  char name[64];
  char channel[128];
} AnchorContact;

typedef struct {
  char aoi_id[ANCHOR_ID_LEN];
  char name[ANCHOR_NAME_LEN];
  char country[64];
  char authority[128];
  double bbox[4]; /* lon_min, lat_min, lon_max, lat_max */
  double center_lon;
  double center_lat;
  size_t n_receivers;
  AnchorReceiver receivers[ANCHOR_MAX_RECEIVERS];
  size_t n_contacts;
  AnchorContact contacts[8];
} AnchorAoi;

typedef struct {
  char receiver_id[ANCHOR_ID_LEN];
  char ts[ANCHOR_TS_LEN];
  double lat;
  double lon;
  double alt_m;
  int fix_status;
  double cn0_avg_dbhz;
  double cn0_min_dbhz;
  double agc_db; /* lower under strong RFI (jamming/spoofing) */
  int satellites_used;
  AnchorOsnmaStatus osnma_status;
  double pvt_jump_m;
  double clock_bias_ns;
} AnchorGnssSample;

typedef struct {
  char mmsi[16];
  char name[64];
  char ts[ANCHOR_TS_LEN];
  double lat;
  double lon;
  double sog_kn;
  double cog_deg;
  char role[16]; /* trusted | ghost | spoofed */
} AnchorAisReport;

typedef struct {
  char detection_id[ANCHOR_ID_LEN];
  char scene_id[ANCHOR_NAME_LEN];
  char ts[ANCHOR_TS_LEN];
  double lat;
  double lon;
  double length_m_est;
  double confidence;
} AnchorSarDetection;

typedef struct {
  char alert_id[ANCHOR_ID_LEN];
  char ts[ANCHOR_TS_LEN];
  AnchorAlertCode code;
  AnchorSeverity severity;
  char title[ANCHOR_NAME_LEN];
  char summary[ANCHOR_SUMMARY_LEN];
  double lat;
  double lon;
  double evidence_median_cn0;
  double evidence_nearest_sar_m;
  char evidence_mmsi[16];
  int evidence_osnma_failed;
  char recommended[ANCHOR_MAX_ACTIONS][ANCHOR_ACTION_LEN];
  size_t n_recommended;
  double confidence;
} AnchorAlert;

typedef struct {
  size_t n_gnss;
  AnchorGnssSample gnss[ANCHOR_MAX_GNSS];
  size_t n_ais;
  AnchorAisReport ais[ANCHOR_MAX_AIS];
  size_t n_sar;
  AnchorSarDetection sar[ANCHOR_MAX_SAR];
} AnchorTick;

typedef struct {
  char scenario_id[ANCHOR_ID_LEN];
  int t;
  int duration_s;
  int running;
  int trust_score;
  size_t n_gnss;
  AnchorGnssSample gnss[ANCHOR_MAX_GNSS];
  size_t n_ais;
  AnchorAisReport ais[ANCHOR_MAX_AIS];
  size_t n_sar;
  AnchorSarDetection sar[ANCHOR_MAX_SAR];
  size_t n_alerts;
  AnchorAlert alerts[ANCHOR_MAX_ALERTS];
  /* Operational layer (VTS response) */
  int interference_active;
  double interference_lat;
  double interference_lon;
  double interference_radius_m;
  double median_agc;
  char interference_method[64];
  size_t n_risk;
  char risk_mmsi[16][16];
  char risk_name[16][64];
  char risk_reason[16][64];
  size_t n_playbook;
  char playbook[8][ANCHOR_ACTION_LEN];
  char doctrine_refs[256];
} AnchorSiteState;

typedef struct {
  size_t n_alerts;
  AnchorAlert alerts[ANCHOR_MAX_ALERTS];
  int trust_score;
  int interference_active;
  double interference_lat;
  double interference_lon;
  double interference_radius_m;
  double median_agc;
  char interference_method[64];
  size_t n_risk;
  char risk_mmsi[16][16];
  char risk_name[16][64];
  char risk_reason[16][64];
  size_t n_playbook;
  char playbook[8][ANCHOR_ACTION_LEN];
  char doctrine_refs[256];
} AnchorFusionResult;

const char *anchor_alert_code_str(AnchorAlertCode code);
const char *anchor_severity_str(AnchorSeverity sev);
const char *anchor_osnma_str(AnchorOsnmaStatus st);
AnchorOsnmaStatus anchor_osnma_from_str(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_MODELS_H */
