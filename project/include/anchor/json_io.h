#ifndef ANCHOR_JSON_IO_H
#define ANCHOR_JSON_IO_H

#include "anchor/models.h"

#ifdef __cplusplus
extern "C" {
#endif

int anchor_load_aoi(const char *path, AnchorAoi *out);
int anchor_load_sar_geojson(const char *path, AnchorSarDetection *out, size_t max_n, size_t *n_out);

typedef struct {
  char id[ANCHOR_ID_LEN];
  char name[ANCHOR_NAME_LEN];
  int duration_s;
} AnchorScenarioInfo;

int anchor_load_scenario_index(const char *path, AnchorScenarioInfo *out, size_t max_n, size_t *n_out);

typedef struct {
  int t;
  AnchorTick tick;
  char sar_file[ANCHOR_NAME_LEN];
  int has_gnss;
  int has_ais;
  int has_sar_file;
  int has_sar; /* inline SAR array in timeline tick */
} AnchorKeyframe;

typedef struct {
  char scenario_id[ANCHOR_ID_LEN];
  char name[ANCHOR_NAME_LEN];
  int duration_s;
  int tick_s;
  size_t n_frames;
  AnchorKeyframe *frames;
} AnchorScenarioData;

int anchor_load_scenario(const char *path, AnchorScenarioData *out);
void anchor_scenario_data_free(AnchorScenarioData *s);

char *anchor_state_to_json(const AnchorSiteState *st);
char *anchor_alert_to_json(const AnchorAlert *a);
char *anchor_site_meta_to_json(const AnchorAoi *aoi, int trust_score);
char *anchor_scenarios_to_json(const AnchorScenarioInfo *list, size_t n);
char *anchor_incident_to_json(const AnchorSiteState *st, const AnchorAoi *aoi);
int anchor_incident_save(const char *data_root, const AnchorSiteState *st, const AnchorAoi *aoi,
                         char *out_path, size_t out_path_sz);
char *anchor_incidents_index_json(const char *data_root);

typedef struct {
  char id[ANCHOR_ID_LEN];
  char name[ANCHOR_NAME_LEN];
  char aoi_file[ANCHOR_NAME_LEN];
  char country[64];
} AnchorSiteInfo;

int anchor_load_sites_index(const char *path, AnchorSiteInfo *out, size_t max_n, size_t *n_out);
char *anchor_sites_to_json(const AnchorSiteInfo *list, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_JSON_IO_H */
