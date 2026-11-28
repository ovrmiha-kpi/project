#include "anchor/alert_bus.h"
#include "anchor/http_server.h"
#include "anchor/json_io.h"
#include "anchor/scenario.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static volatile int g_running = 1;
BOOL WINAPI console_handler(DWORD type) {
  (void)type;
  g_running = 0;
  return TRUE;
}
#else
#include <signal.h>
static volatile int g_running = 1;
static void on_sig(int sig) {
  (void)sig;
  g_running = 0;
}
#endif

typedef struct {
  AnchorHttpServer *http;
  AnchorAlertBus *bus;
} AppCtx;

static void on_tick(const AnchorSiteState *state, const AnchorAlert *new_alerts, size_t n_new,
                    void *userdata) {
  AppCtx *ctx = (AppCtx *)userdata;
  size_t i;
  if (!ctx || !ctx->http) return;
  for (i = 0; i < n_new; i++) {
    anchor_alert_bus_publish(ctx->bus, &new_alerts[i]);
    anchor_http_broadcast_alert(ctx->http, &new_alerts[i]);
  }
  anchor_http_broadcast_tick(ctx->http, state);
}

static void on_ended(const char *scenario_id, void *userdata) {
  AppCtx *ctx = (AppCtx *)userdata;
  if (!ctx || !ctx->http) return;
  anchor_http_broadcast_ended(ctx->http, scenario_id);
}

static void usage(const char *argv0) {
  printf("Usage: %s [--data DIR] [--web DIR] [--port N]\n", argv0);
}

int main(int argc, char **argv) {
  const char *data_dir = "data";
  const char *web_dir = "web";
  int port = 8080;
  int i;
  char aoi_path[640];
  AnchorAoi aoi;
  AnchorScenarioPlayer *player = NULL;
  AnchorAlertBus *bus = NULL;
  AnchorHttpServer *http = NULL;
  AppCtx ctx;

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
      data_dir = argv[++i];
    } else if (strcmp(argv[i], "--web") == 0 && i + 1 < argc) {
      web_dir = argv[++i];
    } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
      port = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--help") == 0) {
      usage(argv[0]);
      return 0;
    }
  }

#ifdef _WIN32
  SetConsoleCtrlHandler(console_handler, TRUE);
#else
  signal(SIGINT, on_sig);
  signal(SIGTERM, on_sig);
#endif

  snprintf(aoi_path, sizeof(aoi_path), "%s/aoi/gdansk.json", data_dir);
  if (anchor_load_aoi(aoi_path, &aoi) != 0) {
    fprintf(stderr, "Failed to load AOI: %s\n", aoi_path);
    return 1;
  }

  bus = anchor_alert_bus_create(64);
  player = anchor_scenario_create(data_dir, &aoi);
  if (!bus || !player) {
    fprintf(stderr, "Init failed\n");
    return 1;
  }

  http = anchor_http_create(web_dir, port, player, bus, &aoi);
  if (!http) return 1;

  ctx.http = http;
  ctx.bus = bus;
  anchor_scenario_set_callbacks(player, on_tick, on_ended, &ctx);

  printf("ANCHOR ready. Open http://localhost:%d\n", port);
  while (g_running) {
    anchor_http_poll(http, 100);
  }

  anchor_http_destroy(http);
  anchor_scenario_destroy(player);
  anchor_alert_bus_destroy(bus);
  printf("ANCHOR stopped.\n");
  return 0;
}
