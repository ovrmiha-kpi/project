# ANCHOR — Module map

How files interact. Domain logic never talks to the browser directly.

---

## Dependency graph

```mermaid
flowchart TB
  main[src/main.c]

  http[src/http_server.c]
  scenario[src/scenario.c]
  fusion[src/fusion.c]
  rules[src/rules.c]
  geo[src/geo.c]
  json_io[src/json_io.c]
  alert_bus[src/alert_bus.c]
  models[include/anchor/models.h]

  cjson[third_party/cjson]
  mongoose[third_party/mongoose]

  main --> http
  main --> scenario
  main --> fusion
  main --> alert_bus

  http --> mongoose
  http --> scenario
  http --> alert_bus
  http --> json_io

  scenario --> json_io
  scenario --> fusion
  scenario --> models

  fusion --> rules
  fusion --> models
  fusion --> alert_bus

  rules --> geo
  rules --> models

  json_io --> cjson
  json_io --> models

  geo --> models
  alert_bus --> models
```

---

## Who reads which data files

```mermaid
flowchart LR
  aoi[data/aoi/gdansk.json] --> json_io
  idx[data/scenarios/index.json] --> json_io
  sc[data/scenarios/0X_*.json] --> json_io
  sar[data/sar/*.geojson] --> json_io
  json_io --> scenario
  web[web/*] --> http_server
```

| Path | Reader | When |
|------|--------|------|
| `data/aoi/gdansk.json` | `json_io` → `scenario` | startup / site API |
| `data/scenarios/index.json` | `json_io` → `http_server` | `GET /api/scenarios` |
| `data/scenarios/*.json` | `json_io` → `scenario` | scenario load |
| `data/sar/*.geojson` | `json_io` | referenced by timeline tick |
| `web/**` | `http_server` | static GET |

---

## Struct ownership (logical classes)

```mermaid
classDiagram
  class AnchorScenarioPlayer {
    +load(id)
    +start()
    +stop()
    +on_timer()
    +state() SiteState
  }

  class AnchorFusion {
    +create(surveyed[])
    +evaluate(tick) FusionResult
  }

  class AnchorRules {
    +eval_jamming()
    +eval_spoofing_signal()
    +match_ais_sar()
    +trust_score()
  }

  class AnchorGeo {
    +haversine_m()
    +nearest()
  }

  class AnchorAlertBus {
    +publish(alert)
    +subscribe(cb)
  }

  class AnchorHttpServer {
    +start(port)
    +poll()
  }

  class AnchorSiteState {
    +t
    +trust_score
    +gnss[]
    +ais[]
    +sar[]
    +alerts[]
  }

  AnchorScenarioPlayer --> AnchorFusion : evaluate each tick
  AnchorFusion --> AnchorRules : apply detectors
  AnchorRules --> AnchorGeo : distances
  AnchorScenarioPlayer --> AnchorSiteState : updates
  AnchorScenarioPlayer --> AnchorAlertBus : publish
  AnchorHttpServer --> AnchorScenarioPlayer : control + snapshot
  AnchorHttpServer --> AnchorAlertBus : WS fanout
```

---

## Build targets

| Target | Type | Sources |
|--------|------|---------|
| `anchor-server` | executable | all `src/*.c` + cJSON + mongoose |
| `anchor-tests` | executable | `tests/*.c` + geo/rules/fusion (no HTTP) |
