#include "anchor/http_server.h"

#include "anchor/json_io.h"
#include "cJSON.h"
#include "mongoose.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct AnchorHttpServer {
  struct mg_mgr mgr;
  char web_root[512];
  char listen_url[64];
  AnchorScenarioPlayer *player;
  AnchorAlertBus *bus;
  AnchorAoi *aoi;
  int tick_ms;
};

static void send_json(struct mg_connection *c, int status, const char *json) {
  mg_http_reply(c, status,
                "Content-Type: application/json\r\n"
                "Access-Control-Allow-Origin: *\r\n",
                "%s", json ? json : "{}");
}

static void broadcast_text(AnchorHttpServer *s, const char *msg) {
  struct mg_connection *c;
  if (!s || !msg) return;
  for (c = s->mgr.conns; c != NULL; c = c->next) {
    if (c->is_websocket) {
      mg_ws_send(c, msg, strlen(msg), WEBSOCKET_OP_TEXT);
    }
  }
}

void anchor_http_broadcast_tick(AnchorHttpServer *s, const AnchorSiteState *state) {
  char *state_json;
  char *msg;
  size_t need;
  if (!s || !state) return;
  state_json = anchor_state_to_json(state);
  if (!state_json) return;
  need = strlen(state_json) + 128;
  msg = (char *)malloc(need);
  if (!msg) {
    free(state_json);
    return;
  }
  snprintf(msg, need, "{\"type\":\"tick\",\"t\":%d,\"scenario_id\":\"%s\",\"state\":%s}",
           state->t, state->scenario_id, state_json);
  broadcast_text(s, msg);
  free(msg);
  free(state_json);
}

void anchor_http_broadcast_alert(AnchorHttpServer *s, const AnchorAlert *alert) {
  char *aj;
  char *msg;
  size_t need;
  if (!s || !alert) return;
  aj = anchor_alert_to_json(alert);
  if (!aj) return;
  need = strlen(aj) + 64;
  msg = (char *)malloc(need);
  if (!msg) {
    free(aj);
    return;
  }
  snprintf(msg, need, "{\"type\":\"alert\",\"alert\":%s}", aj);
  broadcast_text(s, msg);
  free(msg);
  free(aj);
}

void anchor_http_broadcast_ended(AnchorHttpServer *s, const char *scenario_id) {
  char msg[256];
  if (!s) return;
  snprintf(msg, sizeof(msg), "{\"type\":\"scenario_ended\",\"scenario_id\":\"%s\"}",
           scenario_id ? scenario_id : "");
  broadcast_text(s, msg);
}

static int starts_with(struct mg_str s, const char *prefix) {
  size_t n = strlen(prefix);
  return s.len >= n && memcmp(s.buf, prefix, n) == 0;
}

static void handle_api(struct mg_connection *c, struct mg_http_message *hm, AnchorHttpServer *s) {
  if (mg_match(hm->uri, mg_str("/health"), NULL) || mg_match(hm->uri, mg_str("/api/health"), NULL)) {
    send_json(c, 200, "{\"status\":\"ok\",\"service\":\"anchor-server\"}");
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/site"), NULL)) {
    const AnchorSiteState *st = anchor_scenario_state(s->player);
    char *json = anchor_site_meta_to_json(s->aoi, st ? st->trust_score : 100);
    send_json(c, 200, json);
    free(json);
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/sites"), NULL) && mg_strcmp(hm->method, mg_str("GET")) == 0) {
    AnchorSiteInfo list[16];
    size_t n = 0;
    char path[640];
    char *json;
    snprintf(path, sizeof(path), "%s/sites/index.json", anchor_scenario_data_root(s->player));
    if (anchor_load_sites_index(path, list, 16, &n) != 0) n = 0;
    json = anchor_sites_to_json(list, n);
    send_json(c, 200, json);
    free(json);
    return;
  }

  {
    struct mg_str caps[2];
    memset(caps, 0, sizeof(caps));
    if (mg_match(hm->uri, mg_str("/api/sites/*/select"), caps) &&
        mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char id[64];
      AnchorSiteInfo list[16];
      size_t n = 0, i;
      char path[640];
      AnchorAoi loaded;
      size_t ncopy;
      ncopy = caps[0].len < sizeof(id) - 1 ? caps[0].len : sizeof(id) - 1;
      memcpy(id, caps[0].buf, ncopy);
      id[ncopy] = '\0';
      snprintf(path, sizeof(path), "%s/sites/index.json", anchor_scenario_data_root(s->player));
      if (anchor_load_sites_index(path, list, 16, &n) != 0) {
        send_json(c, 500, "{\"ok\":false,\"error\":\"sites_index\"}");
        return;
      }
      for (i = 0; i < n; i++) {
        if (strcmp(list[i].id, id) == 0) break;
      }
      if (i >= n) {
        send_json(c, 404, "{\"ok\":false,\"error\":\"site_not_found\"}");
        return;
      }
      snprintf(path, sizeof(path), "%s/%s", anchor_scenario_data_root(s->player), list[i].aoi_file);
      if (anchor_load_aoi(path, &loaded) != 0) {
        send_json(c, 500, "{\"ok\":false,\"error\":\"aoi_load_failed\"}");
        return;
      }
      *s->aoi = loaded;
      anchor_scenario_set_aoi(s->player, s->aoi);
      {
        char buf[160];
        snprintf(buf, sizeof(buf), "{\"ok\":true,\"site_id\":\"%s\",\"name\":\"%s\"}", s->aoi->aoi_id,
                 s->aoi->name);
        send_json(c, 200, buf);
      }
      (void)ncopy;
      return;
    }
  }

  if (mg_match(hm->uri, mg_str("/api/speed"), NULL) && mg_strcmp(hm->method, mg_str("POST")) == 0) {
    int speed = 1;
    char tmp[128];
    size_t n = hm->body.len < sizeof(tmp) - 1 ? hm->body.len : sizeof(tmp) - 1;
    memcpy(tmp, hm->body.buf, n);
    tmp[n] = '\0';
    {
      cJSON *body = cJSON_Parse(tmp);
      if (body) {
        cJSON *sp = cJSON_GetObjectItemCaseSensitive(body, "speed");
        if (cJSON_IsNumber(sp)) speed = sp->valueint;
        cJSON_Delete(body);
      }
    }
    anchor_scenario_set_speed(s->player, speed);
    {
      char buf[64];
      snprintf(buf, sizeof(buf), "{\"ok\":true,\"speed\":%d}", anchor_scenario_speed(s->player));
      send_json(c, 200, buf);
    }
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/speed"), NULL) && mg_strcmp(hm->method, mg_str("GET")) == 0) {
    char buf[64];
    snprintf(buf, sizeof(buf), "{\"speed\":%d}", anchor_scenario_speed(s->player));
    send_json(c, 200, buf);
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/scenarios"), NULL) && mg_strcmp(hm->method, mg_str("GET")) == 0) {
    AnchorScenarioInfo list[16];
    size_t n = 0;
    char *json;
    anchor_scenario_list(s->player, list, 16, &n);
    json = anchor_scenarios_to_json(list, n);
    send_json(c, 200, json);
    free(json);
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/scenarios/stop"), NULL) &&
      mg_strcmp(hm->method, mg_str("POST")) == 0) {
    anchor_scenario_stop(s->player);
    send_json(c, 200, "{\"ok\":true}");
    return;
  }

  {
    struct mg_str caps[2];
    memset(caps, 0, sizeof(caps));
    if (mg_match(hm->uri, mg_str("/api/scenarios/*/start"), caps) &&
        mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char id[64];
      size_t n = caps[0].len < sizeof(id) - 1 ? caps[0].len : sizeof(id) - 1;
      memcpy(id, caps[0].buf, n);
      id[n] = '\0';
      if (anchor_scenario_load(s->player, id) != 0) {
        send_json(c, 404, "{\"ok\":false,\"error\":\"scenario_not_found\"}");
        return;
      }
      if (anchor_scenario_start(s->player) != 0) {
        send_json(c, 500, "{\"ok\":false,\"error\":\"start_failed\"}");
        return;
      }
      {
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"ok\":true,\"scenario_id\":\"%s\"}", id);
        send_json(c, 200, buf);
      }
      return;
    }
  }

  if (mg_match(hm->uri, mg_str("/api/state"), NULL)) {
    const AnchorSiteState *st = anchor_scenario_state(s->player);
    char *json = anchor_state_to_json(st);
    send_json(c, 200, json ? json : "{}");
    free(json);
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/incident"), NULL) && mg_strcmp(hm->method, mg_str("GET")) == 0) {
    const AnchorSiteState *st = anchor_scenario_state(s->player);
    char *json = anchor_incident_to_json(st, s->aoi);
    send_json(c, 200, json ? json : "{}");
    free(json);
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/incident/archive"), NULL) &&
      mg_strcmp(hm->method, mg_str("POST")) == 0) {
    const AnchorSiteState *st = anchor_scenario_state(s->player);
    char saved[640];
    if (anchor_incident_save(anchor_scenario_data_root(s->player), st, s->aoi, saved, sizeof(saved)) !=
        0) {
      send_json(c, 500, "{\"ok\":false,\"error\":\"save_failed\"}");
      return;
    }
    {
      cJSON *o = cJSON_CreateObject();
      char *json;
      cJSON_AddBoolToObject(o, "ok", 1);
      cJSON_AddStringToObject(o, "path", saved);
      json = cJSON_PrintUnformatted(o);
      cJSON_Delete(o);
      send_json(c, 200, json);
      free(json);
    }
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/incidents"), NULL)) {
    char *json = anchor_incidents_index_json(anchor_scenario_data_root(s->player));
    send_json(c, 200, json);
    free(json);
    return;
  }

  if (mg_match(hm->uri, mg_str("/api/alerts"), NULL)) {
    AnchorAlert recent[32];
    size_t n = anchor_alert_bus_recent(s->bus, recent, 32);
    cJSON *o = cJSON_CreateObject();
    cJSON *active = cJSON_CreateArray();
    cJSON *rec = cJSON_CreateArray();
    const AnchorSiteState *st = anchor_scenario_state(s->player);
    size_t i;
    char *json;
    if (st) {
      for (i = 0; i < st->n_alerts; i++) {
        char *aj = anchor_alert_to_json(&st->alerts[i]);
        if (aj) {
          cJSON_AddItemToArray(active, cJSON_Parse(aj));
          free(aj);
        }
      }
    }
    for (i = 0; i < n; i++) {
      char *aj = anchor_alert_to_json(&recent[i]);
      if (aj) {
        cJSON_AddItemToArray(rec, cJSON_Parse(aj));
        free(aj);
      }
    }
    cJSON_AddItemToObject(o, "active", active);
    cJSON_AddItemToObject(o, "recent", rec);
    json = cJSON_PrintUnformatted(o);
    cJSON_Delete(o);
    send_json(c, 200, json);
    free(json);
    return;
  }

  (void)starts_with;
  send_json(c, 404, "{\"error\":\"not_found\"}");
}

static void ev_handler(struct mg_connection *c, int ev, void *ev_data) {
  AnchorHttpServer *s = (AnchorHttpServer *)c->fn_data;
  if (ev == MG_EV_HTTP_MSG) {
    struct mg_http_message *hm = (struct mg_http_message *)ev_data;
    if (mg_match(hm->uri, mg_str("/ws"), NULL)) {
      mg_ws_upgrade(c, hm, NULL);
      return;
    }
    if (hm->uri.len >= 4 && memcmp(hm->uri.buf, "/api", 4) == 0) {
      handle_api(c, hm, s);
      return;
    }
    if (mg_match(hm->uri, mg_str("/health"), NULL)) {
      handle_api(c, hm, s);
      return;
    }
    {
      struct mg_http_serve_opts opts;
      memset(&opts, 0, sizeof(opts));
      opts.root_dir = s->web_root;
      mg_http_serve_dir(c, hm, &opts);
    }
  }
}

static void timer_fn(void *arg) {
  AnchorHttpServer *s = (AnchorHttpServer *)arg;
  int n;
  int i;
  if (!s || !s->player) return;
  n = anchor_scenario_speed(s->player);
  if (n < 1) n = 1;
  for (i = 0; i < n; i++) {
    if (!anchor_scenario_is_running(s->player)) break;
    anchor_scenario_on_timer(s->player);
  }
}

AnchorHttpServer *anchor_http_create(const char *web_root, int port, AnchorScenarioPlayer *player,
                                     AnchorAlertBus *bus, AnchorAoi *aoi) {
  AnchorHttpServer *s = (AnchorHttpServer *)calloc(1, sizeof(AnchorHttpServer));
  if (!s) return NULL;
  snprintf(s->web_root, sizeof(s->web_root), "%s", web_root ? web_root : "web");
  snprintf(s->listen_url, sizeof(s->listen_url), "http://0.0.0.0:%d", port > 0 ? port : 8080);
  s->player = player;
  s->bus = bus;
  s->aoi = aoi;
  s->tick_ms = 1000;
  mg_mgr_init(&s->mgr);
  if (!mg_http_listen(&s->mgr, s->listen_url, ev_handler, s)) {
    fprintf(stderr, "ANCHOR: failed to listen on %s\n", s->listen_url);
    mg_mgr_free(&s->mgr);
    free(s);
    return NULL;
  }
  mg_timer_add(&s->mgr, (unsigned long)s->tick_ms, MG_TIMER_REPEAT, timer_fn, s);
  printf("ANCHOR listening on %s (web=%s)\n", s->listen_url, s->web_root);
  return s;
}

void anchor_http_destroy(AnchorHttpServer *s) {
  if (!s) return;
  mg_mgr_free(&s->mgr);
  free(s);
}

int anchor_http_poll(AnchorHttpServer *s, int timeout_ms) {
  if (!s) return -1;
  mg_mgr_poll(&s->mgr, timeout_ms);
  return 0;
}
