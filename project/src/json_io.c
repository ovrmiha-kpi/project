#include "anchor/json_io.h"

#include "cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

static char *read_file(const char *path, long *out_len) {
  FILE *f = fopen(path, "rb");
  long len;
  char *buf;
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (len < 0) {
    fclose(f);
    return NULL;
  }
  buf = (char *)malloc((size_t)len + 1);
  if (!buf) {
    fclose(f);
    return NULL;
  }
  if (fread(buf, 1, (size_t)len, f) != (size_t)len) {
    free(buf);
    fclose(f);
    return NULL;
  }
  buf[len] = '\0';
  fclose(f);
  if (out_len) *out_len = len;
  return buf;
}

static void copy_str(char *dst, size_t dst_sz, const cJSON *obj, const char *key) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
  if (cJSON_IsString(v) && v->valuestring) {
    snprintf(dst, dst_sz, "%s", v->valuestring);
  } else {
    dst[0] = '\0';
  }
}

static double get_num(const cJSON *obj, const char *key, double def) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
  if (cJSON_IsNumber(v)) return v->valuedouble;
  return def;
}

static int get_int(const cJSON *obj, const char *key, int def) {
  const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
  if (cJSON_IsNumber(v)) return v->valueint;
  return def;
}

int anchor_load_aoi(const char *path, AnchorAoi *out) {
  char *text;
  cJSON *root;
  cJSON *bbox;
  cJSON *recs;
  cJSON *it;
  size_t n = 0;
  if (!path || !out) return -1;
  memset(out, 0, sizeof(*out));
  text = read_file(path, NULL);
  if (!text) return -1;
  root = cJSON_Parse(text);
  free(text);
  if (!root) return -1;

  copy_str(out->aoi_id, sizeof(out->aoi_id), root, "aoi_id");
  copy_str(out->name, sizeof(out->name), root, "name");
  copy_str(out->country, sizeof(out->country), root, "country");
  copy_str(out->authority, sizeof(out->authority), root, "authority");
  out->center_lon = get_num(root, "center_lon", 18.70);
  out->center_lat = get_num(root, "center_lat", 54.40);
  bbox = cJSON_GetObjectItemCaseSensitive(root, "bbox");
  if (cJSON_IsArray(bbox) && cJSON_GetArraySize(bbox) >= 4) {
    out->bbox[0] = cJSON_GetArrayItem(bbox, 0)->valuedouble;
    out->bbox[1] = cJSON_GetArrayItem(bbox, 1)->valuedouble;
    out->bbox[2] = cJSON_GetArrayItem(bbox, 2)->valuedouble;
    out->bbox[3] = cJSON_GetArrayItem(bbox, 3)->valuedouble;
  }
  recs = cJSON_GetObjectItemCaseSensitive(root, "receivers");
  cJSON_ArrayForEach(it, recs) {
    if (n >= ANCHOR_MAX_RECEIVERS) break;
    copy_str(out->receivers[n].id, sizeof(out->receivers[n].id), it, "id");
    copy_str(out->receivers[n].role, sizeof(out->receivers[n].role), it, "role");
    out->receivers[n].lat = get_num(it, "lat", 0);
    out->receivers[n].lon = get_num(it, "lon", 0);
    out->receivers[n].alt_m = get_num(it, "alt_m", 0);
    n++;
  }
  out->n_receivers = n;
  {
    cJSON *contacts = cJSON_GetObjectItemCaseSensitive(root, "contacts");
    size_t nc = 0;
    cJSON_ArrayForEach(it, contacts) {
      if (nc >= 8) break;
      copy_str(out->contacts[nc].role, sizeof(out->contacts[nc].role), it, "role");
      copy_str(out->contacts[nc].name, sizeof(out->contacts[nc].name), it, "name");
      copy_str(out->contacts[nc].channel, sizeof(out->contacts[nc].channel), it, "channel");
      nc++;
    }
    out->n_contacts = nc;
  }
  cJSON_Delete(root);
  return 0;
}

int anchor_load_sar_geojson(const char *path, AnchorSarDetection *out, size_t max_n, size_t *n_out) {
  char *text;
  cJSON *root;
  cJSON *features;
  cJSON *feat;
  size_t n = 0;
  if (!path || !out || !n_out) return -1;
  *n_out = 0;
  text = read_file(path, NULL);
  if (!text) return -1;
  root = cJSON_Parse(text);
  free(text);
  if (!root) return -1;
  features = cJSON_GetObjectItemCaseSensitive(root, "features");
  cJSON_ArrayForEach(feat, features) {
    cJSON *props;
    cJSON *geom;
    cJSON *coords;
    if (n >= max_n) break;
    props = cJSON_GetObjectItemCaseSensitive(feat, "properties");
    geom = cJSON_GetObjectItemCaseSensitive(feat, "geometry");
    coords = geom ? cJSON_GetObjectItemCaseSensitive(geom, "coordinates") : NULL;
    memset(&out[n], 0, sizeof(out[n]));
    if (props) {
      copy_str(out[n].detection_id, sizeof(out[n].detection_id), props, "detection_id");
      copy_str(out[n].scene_id, sizeof(out[n].scene_id), props, "scene_id");
      copy_str(out[n].ts, sizeof(out[n].ts), props, "ts");
      out[n].length_m_est = get_num(props, "length_m_est", 0);
      out[n].confidence = get_num(props, "confidence", 0.8);
    }
    if (cJSON_IsArray(coords) && cJSON_GetArraySize(coords) >= 2) {
      out[n].lon = cJSON_GetArrayItem(coords, 0)->valuedouble;
      out[n].lat = cJSON_GetArrayItem(coords, 1)->valuedouble;
    }
    n++;
  }
  *n_out = n;
  cJSON_Delete(root);
  return 0;
}

int anchor_load_scenario_index(const char *path, AnchorScenarioInfo *out, size_t max_n,
                               size_t *n_out) {
  char *text;
  cJSON *root;
  cJSON *arr;
  cJSON *it;
  size_t n = 0;
  if (!path || !out || !n_out) return -1;
  *n_out = 0;
  text = read_file(path, NULL);
  if (!text) return -1;
  root = cJSON_Parse(text);
  free(text);
  if (!root) return -1;
  arr = cJSON_GetObjectItemCaseSensitive(root, "scenarios");
  if (!arr) arr = root;
  cJSON_ArrayForEach(it, arr) {
    if (n >= max_n) break;
    memset(&out[n], 0, sizeof(out[n]));
    copy_str(out[n].id, sizeof(out[n].id), it, "id");
    copy_str(out[n].name, sizeof(out[n].name), it, "name");
    out[n].duration_s = get_int(it, "duration_s", 60);
    n++;
  }
  *n_out = n;
  cJSON_Delete(root);
  return 0;
}

static void parse_gnss_array(cJSON *arr, AnchorTick *tick) {
  cJSON *it;
  tick->n_gnss = 0;
  cJSON_ArrayForEach(it, arr) {
    AnchorGnssSample *g;
    char osnma[32];
    if (tick->n_gnss >= ANCHOR_MAX_GNSS) break;
    g = &tick->gnss[tick->n_gnss];
    memset(g, 0, sizeof(*g));
    copy_str(g->receiver_id, sizeof(g->receiver_id), it, "receiver_id");
    copy_str(g->ts, sizeof(g->ts), it, "ts");
    g->lat = get_num(it, "lat", 0);
    g->lon = get_num(it, "lon", 0);
    g->alt_m = get_num(it, "alt_m", 0);
    g->fix_status = get_int(it, "fix_status", 3);
    g->cn0_avg_dbhz = get_num(it, "cn0_avg_dbhz", 40);
    g->cn0_min_dbhz = get_num(it, "cn0_min_dbhz", 35);
    g->agc_db = get_num(it, "agc_db", 42);
    g->satellites_used = get_int(it, "satellites_used", 8);
    copy_str(osnma, sizeof(osnma), it, "osnma_status");
    g->osnma_status = anchor_osnma_from_str(osnma);
    g->pvt_jump_m = get_num(it, "pvt_jump_m", 0);
    g->clock_bias_ns = get_num(it, "clock_bias_ns", 0);
    tick->n_gnss++;
  }
}

static void parse_ais_array(cJSON *arr, AnchorTick *tick) {
  cJSON *it;
  tick->n_ais = 0;
  cJSON_ArrayForEach(it, arr) {
    AnchorAisReport *a;
    if (tick->n_ais >= ANCHOR_MAX_AIS) break;
    a = &tick->ais[tick->n_ais];
    memset(a, 0, sizeof(*a));
    copy_str(a->mmsi, sizeof(a->mmsi), it, "mmsi");
    copy_str(a->name, sizeof(a->name), it, "name");
    copy_str(a->ts, sizeof(a->ts), it, "ts");
    copy_str(a->role, sizeof(a->role), it, "role");
    if (!a->role[0]) snprintf(a->role, sizeof(a->role), "trusted");
    a->lat = get_num(it, "lat", 0);
    a->lon = get_num(it, "lon", 0);
    a->sog_kn = get_num(it, "sog_kn", 0);
    a->cog_deg = get_num(it, "cog_deg", 0);
    tick->n_ais++;
  }
}

static void parse_sar_array(cJSON *arr, AnchorTick *tick) {
  cJSON *it;
  tick->n_sar = 0;
  cJSON_ArrayForEach(it, arr) {
    AnchorSarDetection *d;
    if (tick->n_sar >= ANCHOR_MAX_SAR) break;
    d = &tick->sar[tick->n_sar];
    memset(d, 0, sizeof(*d));
    copy_str(d->detection_id, sizeof(d->detection_id), it, "detection_id");
    copy_str(d->scene_id, sizeof(d->scene_id), it, "scene_id");
    copy_str(d->ts, sizeof(d->ts), it, "ts");
    d->lat = get_num(it, "lat", 0);
    d->lon = get_num(it, "lon", 0);
    d->length_m_est = get_num(it, "length_m_est", 0);
    d->confidence = get_num(it, "confidence", 0.85);
    tick->n_sar++;
  }
}

int anchor_load_scenario(const char *path, AnchorScenarioData *out) {
  char *text;
  cJSON *root;
  cJSON *timeline;
  cJSON *it;
  size_t n = 0;
  size_t cap = 0;
  if (!path || !out) return -1;
  memset(out, 0, sizeof(*out));
  text = read_file(path, NULL);
  if (!text) return -1;
  root = cJSON_Parse(text);
  free(text);
  if (!root) return -1;

  copy_str(out->scenario_id, sizeof(out->scenario_id), root, "scenario_id");
  copy_str(out->name, sizeof(out->name), root, "name");
  out->duration_s = get_int(root, "duration_s", 60);
  out->tick_s = get_int(root, "tick_s", 1);
  timeline = cJSON_GetObjectItemCaseSensitive(root, "timeline");
  if (!cJSON_IsArray(timeline)) {
    cJSON_Delete(root);
    return -1;
  }

  cJSON_ArrayForEach(it, timeline) { cap++; }
  out->frames = (AnchorKeyframe *)calloc(cap ? cap : 1, sizeof(AnchorKeyframe));
  if (!out->frames) {
    cJSON_Delete(root);
    return -1;
  }

  cJSON_ArrayForEach(it, timeline) {
    AnchorKeyframe *kf = &out->frames[n];
    cJSON *gnss;
    cJSON *ais;
    cJSON *sar_file;
    memset(kf, 0, sizeof(*kf));
    kf->t = get_int(it, "t", (int)n);
    gnss = cJSON_GetObjectItemCaseSensitive(it, "gnss");
    ais = cJSON_GetObjectItemCaseSensitive(it, "ais");
    sar_file = cJSON_GetObjectItemCaseSensitive(it, "sar_file");
    {
      cJSON *sar = cJSON_GetObjectItemCaseSensitive(it, "sar");
      if (cJSON_IsArray(gnss)) {
        parse_gnss_array(gnss, &kf->tick);
        kf->has_gnss = 1;
      }
      if (cJSON_IsArray(ais)) {
        parse_ais_array(ais, &kf->tick);
        kf->has_ais = 1;
      }
      if (cJSON_IsArray(sar)) {
        parse_sar_array(sar, &kf->tick);
        kf->has_sar = 1;
      }
    }
    if (cJSON_IsString(sar_file) && sar_file->valuestring) {
      snprintf(kf->sar_file, sizeof(kf->sar_file), "%s", sar_file->valuestring);
      kf->has_sar_file = 1;
    }
    n++;
  }
  out->n_frames = n;
  cJSON_Delete(root);
  return 0;
}

void anchor_scenario_data_free(AnchorScenarioData *s) {
  if (!s) return;
  free(s->frames);
  s->frames = NULL;
  s->n_frames = 0;
}

static cJSON *alert_to_cjson(const AnchorAlert *a) {
  cJSON *o = cJSON_CreateObject();
  cJSON *ev = cJSON_CreateObject();
  cJSON *rec = cJSON_CreateArray();
  size_t i;
  cJSON_AddStringToObject(o, "alert_id", a->alert_id);
  cJSON_AddStringToObject(o, "ts", a->ts);
  cJSON_AddStringToObject(o, "code", anchor_alert_code_str(a->code));
  cJSON_AddStringToObject(o, "severity", anchor_severity_str(a->severity));
  cJSON_AddStringToObject(o, "title", a->title);
  cJSON_AddStringToObject(o, "summary", a->summary);
  cJSON_AddNumberToObject(o, "lat", a->lat);
  cJSON_AddNumberToObject(o, "lon", a->lon);
  cJSON_AddNumberToObject(ev, "median_cn0", a->evidence_median_cn0);
  cJSON_AddNumberToObject(ev, "nearest_sar_m", a->evidence_nearest_sar_m);
  cJSON_AddStringToObject(ev, "mmsi", a->evidence_mmsi);
  cJSON_AddBoolToObject(ev, "osnma_failed", a->evidence_osnma_failed);
  cJSON_AddItemToObject(o, "evidence", ev);
  for (i = 0; i < a->n_recommended; i++) {
    cJSON_AddItemToArray(rec, cJSON_CreateString(a->recommended[i]));
  }
  cJSON_AddItemToObject(o, "recommended_actions", rec);
  cJSON_AddNumberToObject(o, "confidence", a->confidence);
  return o;
}

char *anchor_alert_to_json(const AnchorAlert *a) {
  cJSON *o;
  char *s;
  if (!a) return NULL;
  o = alert_to_cjson(a);
  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}

char *anchor_state_to_json(const AnchorSiteState *st) {
  cJSON *o;
  cJSON *gnss;
  cJSON *ais;
  cJSON *sar;
  cJSON *alerts;
  size_t i;
  char *s;
  if (!st) {
    o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "scenario_id", "");
    cJSON_AddNumberToObject(o, "t", 0);
    cJSON_AddNumberToObject(o, "trust_score", 100);
    cJSON_AddBoolToObject(o, "running", 0);
    cJSON_AddItemToObject(o, "gnss", cJSON_CreateArray());
    cJSON_AddItemToObject(o, "ais", cJSON_CreateArray());
    cJSON_AddItemToObject(o, "sar", cJSON_CreateArray());
    cJSON_AddItemToObject(o, "alerts_active", cJSON_CreateArray());
    s = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    return s;
  }
  o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "scenario_id", st->scenario_id);
  cJSON_AddNumberToObject(o, "t", st->t);
  cJSON_AddNumberToObject(o, "duration_s", st->duration_s);
  cJSON_AddBoolToObject(o, "running", st->running);
  cJSON_AddNumberToObject(o, "trust_score", st->trust_score);

  gnss = cJSON_CreateArray();
  for (i = 0; i < st->n_gnss; i++) {
    cJSON *g = cJSON_CreateObject();
    cJSON_AddStringToObject(g, "receiver_id", st->gnss[i].receiver_id);
    cJSON_AddNumberToObject(g, "lat", st->gnss[i].lat);
    cJSON_AddNumberToObject(g, "lon", st->gnss[i].lon);
    cJSON_AddNumberToObject(g, "fix_status", st->gnss[i].fix_status);
    cJSON_AddNumberToObject(g, "cn0_avg_dbhz", st->gnss[i].cn0_avg_dbhz);
    cJSON_AddNumberToObject(g, "agc_db", st->gnss[i].agc_db);
    cJSON_AddStringToObject(g, "osnma_status", anchor_osnma_str(st->gnss[i].osnma_status));
    cJSON_AddNumberToObject(g, "pvt_jump_m", st->gnss[i].pvt_jump_m);
    cJSON_AddItemToArray(gnss, g);
  }
  cJSON_AddItemToObject(o, "gnss", gnss);

  ais = cJSON_CreateArray();
  for (i = 0; i < st->n_ais; i++) {
    cJSON *a = cJSON_CreateObject();
    cJSON_AddStringToObject(a, "mmsi", st->ais[i].mmsi);
    cJSON_AddStringToObject(a, "name", st->ais[i].name);
    cJSON_AddNumberToObject(a, "lat", st->ais[i].lat);
    cJSON_AddNumberToObject(a, "lon", st->ais[i].lon);
    cJSON_AddNumberToObject(a, "sog_kn", st->ais[i].sog_kn);
    cJSON_AddNumberToObject(a, "cog_deg", st->ais[i].cog_deg);
    cJSON_AddStringToObject(a, "role", st->ais[i].role[0] ? st->ais[i].role : "trusted");
    cJSON_AddItemToArray(ais, a);
  }
  cJSON_AddItemToObject(o, "ais", ais);

  sar = cJSON_CreateArray();
  for (i = 0; i < st->n_sar; i++) {
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "detection_id", st->sar[i].detection_id);
    cJSON_AddStringToObject(d, "scene_id", st->sar[i].scene_id);
    cJSON_AddNumberToObject(d, "lat", st->sar[i].lat);
    cJSON_AddNumberToObject(d, "lon", st->sar[i].lon);
    cJSON_AddNumberToObject(d, "confidence", st->sar[i].confidence);
    cJSON_AddItemToArray(sar, d);
  }
  cJSON_AddItemToObject(o, "sar", sar);

  alerts = cJSON_CreateArray();
  for (i = 0; i < st->n_alerts; i++) {
    cJSON_AddItemToArray(alerts, alert_to_cjson(&st->alerts[i]));
  }
  cJSON_AddItemToObject(o, "alerts_active", alerts);

  {
    cJSON *ops = cJSON_CreateObject();
    cJSON *zone = cJSON_CreateObject();
    cJSON *risk = cJSON_CreateArray();
    cJSON *pb = cJSON_CreateArray();
    cJSON_AddBoolToObject(ops, "interference_active", st->interference_active);
    cJSON_AddNumberToObject(zone, "lat", st->interference_lat);
    cJSON_AddNumberToObject(zone, "lon", st->interference_lon);
    cJSON_AddNumberToObject(zone, "radius_m", st->interference_radius_m);
    cJSON_AddStringToObject(zone, "method", st->interference_method);
    cJSON_AddItemToObject(ops, "zone", zone);
    cJSON_AddNumberToObject(ops, "median_agc", st->median_agc);
    for (i = 0; i < st->n_risk; i++) {
      cJSON *rv = cJSON_CreateObject();
      cJSON_AddStringToObject(rv, "mmsi", st->risk_mmsi[i]);
      cJSON_AddStringToObject(rv, "name", st->risk_name[i]);
      cJSON_AddStringToObject(rv, "reason", st->risk_reason[i]);
      cJSON_AddItemToArray(risk, rv);
    }
    cJSON_AddItemToObject(ops, "vessels_at_risk", risk);
    for (i = 0; i < st->n_playbook; i++) {
      cJSON_AddItemToArray(pb, cJSON_CreateString(st->playbook[i]));
    }
    cJSON_AddItemToObject(ops, "playbook", pb);
    cJSON_AddStringToObject(ops, "doctrine_refs", st->doctrine_refs);
    cJSON_AddItemToObject(o, "ops", ops);
  }

  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}

char *anchor_incident_to_json(const AnchorSiteState *st, const AnchorAoi *aoi) {
  cJSON *o;
  cJSON *alerts;
  cJSON *pb;
  cJSON *risk;
  size_t i;
  char *s;
  if (!st) return NULL;
  o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "report_type", "GNSS_INTERFERENCE_INCIDENT");
  cJSON_AddStringToObject(o, "standard_refs", st->doctrine_refs);
  cJSON_AddStringToObject(o, "aoi_id", aoi ? aoi->aoi_id : "");
  cJSON_AddStringToObject(o, "aoi_name", aoi ? aoi->name : "");
  cJSON_AddStringToObject(o, "scenario_id", st->scenario_id);
  cJSON_AddNumberToObject(o, "t", st->t);
  cJSON_AddNumberToObject(o, "trust_score", st->trust_score);
  cJSON_AddBoolToObject(o, "interference_active", st->interference_active);
  cJSON_AddNumberToObject(o, "estimated_source_lat", st->interference_lat);
  cJSON_AddNumberToObject(o, "estimated_source_lon", st->interference_lon);
  cJSON_AddNumberToObject(o, "estimated_radius_m", st->interference_radius_m);
  cJSON_AddStringToObject(o, "localization_method", st->interference_method);
  cJSON_AddNumberToObject(o, "median_agc_db", st->median_agc);
  alerts = cJSON_CreateArray();
  for (i = 0; i < st->n_alerts; i++) {
    cJSON_AddItemToArray(alerts, alert_to_cjson(&st->alerts[i]));
  }
  cJSON_AddItemToObject(o, "alerts", alerts);
  risk = cJSON_CreateArray();
  for (i = 0; i < st->n_risk; i++) {
    cJSON *rv = cJSON_CreateObject();
    cJSON_AddStringToObject(rv, "mmsi", st->risk_mmsi[i]);
    cJSON_AddStringToObject(rv, "name", st->risk_name[i]);
    cJSON_AddStringToObject(rv, "reason", st->risk_reason[i]);
    cJSON_AddItemToArray(risk, rv);
  }
  cJSON_AddItemToObject(o, "vessels_at_risk", risk);
  pb = cJSON_CreateArray();
  for (i = 0; i < st->n_playbook; i++) cJSON_AddItemToArray(pb, cJSON_CreateString(st->playbook[i]));
  cJSON_AddItemToObject(o, "response_playbook", pb);
  cJSON_AddStringToObject(o, "recommended_next",
                          "Submit to national RFI authority / coast guard cyber desk; retain radar logs");
  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}

char *anchor_site_meta_to_json(const AnchorAoi *aoi, int trust_score) {
  cJSON *o = cJSON_CreateObject();
  cJSON *bbox = cJSON_CreateArray();
  cJSON *recs = cJSON_CreateArray();
  cJSON *contacts = cJSON_CreateArray();
  size_t i;
  char *s;
  if (!aoi) return cJSON_PrintUnformatted(cJSON_CreateObject());
  cJSON_AddStringToObject(o, "aoi_id", aoi->aoi_id);
  cJSON_AddStringToObject(o, "name", aoi->name);
  cJSON_AddStringToObject(o, "country", aoi->country);
  cJSON_AddStringToObject(o, "authority", aoi->authority);
  cJSON_AddItemToArray(bbox, cJSON_CreateNumber(aoi->bbox[0]));
  cJSON_AddItemToArray(bbox, cJSON_CreateNumber(aoi->bbox[1]));
  cJSON_AddItemToArray(bbox, cJSON_CreateNumber(aoi->bbox[2]));
  cJSON_AddItemToArray(bbox, cJSON_CreateNumber(aoi->bbox[3]));
  cJSON_AddItemToObject(o, "bbox", bbox);
  cJSON_AddNumberToObject(o, "center_lon", aoi->center_lon);
  cJSON_AddNumberToObject(o, "center_lat", aoi->center_lat);
  cJSON_AddNumberToObject(o, "trust_score", trust_score);
  for (i = 0; i < aoi->n_receivers; i++) {
    cJSON *r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "id", aoi->receivers[i].id);
    cJSON_AddStringToObject(r, "role", aoi->receivers[i].role);
    cJSON_AddNumberToObject(r, "lat", aoi->receivers[i].lat);
    cJSON_AddNumberToObject(r, "lon", aoi->receivers[i].lon);
    cJSON_AddItemToArray(recs, r);
  }
  cJSON_AddItemToObject(o, "receivers", recs);
  for (i = 0; i < aoi->n_contacts; i++) {
    cJSON *c = cJSON_CreateObject();
    cJSON_AddStringToObject(c, "role", aoi->contacts[i].role);
    cJSON_AddStringToObject(c, "name", aoi->contacts[i].name);
    cJSON_AddStringToObject(c, "channel", aoi->contacts[i].channel);
    cJSON_AddItemToArray(contacts, c);
  }
  cJSON_AddItemToObject(o, "contacts", contacts);
  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}

int anchor_load_sites_index(const char *path, AnchorSiteInfo *out, size_t max_n, size_t *n_out) {
  char *text;
  cJSON *root;
  cJSON *arr;
  cJSON *it;
  size_t n = 0;
  if (!path || !out || !n_out) return -1;
  *n_out = 0;
  text = read_file(path, NULL);
  if (!text) return -1;
  root = cJSON_Parse(text);
  free(text);
  if (!root) return -1;
  arr = cJSON_GetObjectItemCaseSensitive(root, "sites");
  if (!arr) arr = root;
  cJSON_ArrayForEach(it, arr) {
    if (n >= max_n) break;
    memset(&out[n], 0, sizeof(out[n]));
    copy_str(out[n].id, sizeof(out[n].id), it, "id");
    copy_str(out[n].name, sizeof(out[n].name), it, "name");
    copy_str(out[n].aoi_file, sizeof(out[n].aoi_file), it, "aoi_file");
    copy_str(out[n].country, sizeof(out[n].country), it, "country");
    n++;
  }
  *n_out = n;
  cJSON_Delete(root);
  return 0;
}

char *anchor_sites_to_json(const AnchorSiteInfo *list, size_t n) {
  cJSON *o = cJSON_CreateObject();
  cJSON *arr = cJSON_CreateArray();
  size_t i;
  char *s;
  for (i = 0; i < n; i++) {
    cJSON *it = cJSON_CreateObject();
    cJSON_AddStringToObject(it, "id", list[i].id);
    cJSON_AddStringToObject(it, "name", list[i].name);
    cJSON_AddStringToObject(it, "aoi_file", list[i].aoi_file);
    cJSON_AddStringToObject(it, "country", list[i].country);
    cJSON_AddItemToArray(arr, it);
  }
  cJSON_AddItemToObject(o, "sites", arr);
  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}

int anchor_incident_save(const char *data_root, const AnchorSiteState *st, const AnchorAoi *aoi,
                         char *out_path, size_t out_path_sz) {
  char dir[512];
  char path[640];
  char *json;
  FILE *f;
  static unsigned seq = 1;
  if (!data_root || !st) return -1;
  snprintf(dir, sizeof(dir), "%s/incidents", data_root);
#ifdef _WIN32
  _mkdir(dir);
#else
  mkdir(dir, 0755);
#endif
  snprintf(path, sizeof(path), "%s/INC-%s-%04u.json", dir, st->scenario_id[0] ? st->scenario_id : "live",
           seq++);
  json = anchor_incident_to_json(st, aoi);
  if (!json) return -1;
  f = fopen(path, "wb");
  if (!f) {
    free(json);
    return -1;
  }
  fputs(json, f);
  fclose(f);
  free(json);
  if (out_path && out_path_sz) snprintf(out_path, out_path_sz, "%s", path);
  return 0;
}

char *anchor_incidents_index_json(const char *data_root) {
  /* Lightweight stub: report folder path; full directory listing is OS-specific. */
  cJSON *o = cJSON_CreateObject();
  char dir[512];
  char *s;
  snprintf(dir, sizeof(dir), "%s/incidents", data_root ? data_root : "data");
  cJSON_AddStringToObject(o, "folder", dir);
  cJSON_AddStringToObject(o, "note", "Incident JSON files are written here on Export / archive.");
  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}

char *anchor_scenarios_to_json(const AnchorScenarioInfo *list, size_t n) {
  cJSON *o = cJSON_CreateObject();
  cJSON *arr = cJSON_CreateArray();
  size_t i;
  char *s;
  for (i = 0; i < n; i++) {
    cJSON *it = cJSON_CreateObject();
    cJSON_AddStringToObject(it, "id", list[i].id);
    cJSON_AddStringToObject(it, "name", list[i].name);
    cJSON_AddNumberToObject(it, "duration_s", list[i].duration_s);
    cJSON_AddItemToArray(arr, it);
  }
  cJSON_AddItemToObject(o, "scenarios", arr);
  s = cJSON_PrintUnformatted(o);
  cJSON_Delete(o);
  return s;
}
