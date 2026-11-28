# ANCHOR — Architecture

**ANCHOR** = *Authenticated Navigation Cross-check for Harbor Operations Resilience*

CASSINI Hackathon Challenge 1: Cybersecurity for space-based strategic enablers.

---

## 1. Problem

European ports rely on **Galileo/GNSS** and **AIS** for vessel tracking and operations. In conflict-adjacent regions, attackers use:

| Threat | Effect |
|--------|--------|
| **Jamming** | GNSS signal flooded → receivers lose fix |
| **Spoofing** | Fake GNSS messages → false position/time |
| **AIS spoof / ghost** | Fake or shifted vessel track on the operator map |

**Gap:** the operator sees coordinates but cannot tell whether they are trustworthy. GNSS monitors, AIS viewers, and SAR ship detectors exist separately — they are not fused into one cyber early-warning service.

**ANCHOR** cross-checks three layers and raises alerts when they disagree.

---

## 2. Solution overview

```mermaid
flowchart LR
  subgraph inputs [Input layers]
    G[Galileo receiver telemetry]
    A[AIS vessel reports]
    S[Sentinel-1 SAR detections]
  end

  subgraph core [ANCHOR C core]
    P[Scenario player]
    F[Fusion engine]
    R[Rules]
    B[Alert bus]
  end

  subgraph out [Outputs]
    API[HTTP REST + WebSocket]
    UI[Operator map UI]
  end

  G --> P
  A --> P
  S --> P
  P --> F
  F --> R
  F --> B
  B --> API
  F --> API
  API --> UI
```

| Layer | Role |
|-------|------|
| Galileo receivers | Integrity: C/N0, fix, OSNMA status, PVT jump |
| AIS | What the vessel *claims* |
| Copernicus Sentinel-1 | Independent EO ground truth on water |

---

## 3. Language & process layout

| Layer | Language | Role |
|-------|----------|------|
| Fusion, scenarios, alerts, HTTP/WS | **C17** | All business logic, one binary `anchor-server` |
| Operator map | **HTML + JS** | Thin view only — no alert logic |
| Scenarios / AOI | **JSON / GeoJSON** | Editable without rebuild |
| Build | **CMake** | + vendored mongoose + cJSON |

```mermaid
flowchart TB
  subgraph disk [Disk]
    Data[data/*.json]
    WebStatic[web/*]
  end

  subgraph proc [anchor-server process]
    Main[main.c]
    Sc[scenario]
    Fu[fusion]
    Ru[rules]
    Ge[geo]
    Jo[json_io]
    Ab[alert_bus]
    Ht[http_server]
  end

  subgraph br [Browser]
    Map[MapLibre]
    Feed[Alert feed]
  end

  Data --> Jo --> Sc --> Fu --> Ru --> Ge
  Fu --> Ab
  Main --> Ht
  Ht --> Sc
  Ht --> Ab
  WebStatic --> Ht
  Ht -->|JSON REST/WS| Map
  Ht --> Feed
```

---

## 4. Module map (C “classes” = opaque structs)

```mermaid
flowchart TB
  Main[main.c] --> Http[http_server]
  Main --> Player[scenario]
  Http --> Player
  Http --> Bus[alert_bus]
  Http --> Fusion[fusion]
  Player --> Json[json_io]
  Player --> Fusion
  Fusion --> Rules[rules]
  Fusion --> Geo[geo]
  Fusion --> Models[models.h]
  Rules --> Geo
  Rules --> Models
  Fusion --> Bus
  Json --> Models
```

| Module | Files | Responsibility |
|--------|-------|----------------|
| models | `include/anchor/models.h` | Structs & enums |
| geo | `geo.h` / `geo.c` | Haversine, nearest, bbox |
| json_io | `json_io.h` / `json_io.c` | Load AOI, scenarios, SAR; dump state JSON |
| rules | `rules.h` / `rules.c` | Jamming / spoof / AIS↔SAR matching |
| fusion | `fusion.h` / `fusion.c` | Evaluate one tick → alerts + trust |
| scenario | `scenario.h` / `scenario.c` | Load timeline, advance ticks, inherit frames |
| alert_bus | `alert_bus.h` / `alert_bus.c` | Ring buffer + subscriber callbacks |
| http_server | `http_server.h` / `http_server.c` | mongoose REST + WS + static files |
| main | `main.c` | CLI, init, event loop |

---

## 5. Tick sequence (runtime interaction)

```mermaid
sequenceDiagram
  participant T as mongoose timer
  participant Sc as ScenarioPlayer
  participant Fu as Fusion
  participant Ru as Rules
  participant Ge as Geo
  participant Ab as AlertBus
  participant WS as WebSocket clients
  participant UI as web JS

  T->>Sc: on_timer()
  Sc->>Sc: build Tick from timeline[t]
  Sc->>Fu: evaluate(tick)
  Fu->>Ru: eval_jamming
  Fu->>Ru: eval_spoofing_signal
  Fu->>Ru: match_ais_sar
  Ru->>Ge: haversine_m
  Fu-->>Sc: alerts + trust_score
  Sc->>Sc: update SiteState
  Sc->>Ab: publish new alerts
  Ab->>WS: alert JSON
  Sc->>WS: tick snapshot JSON
  WS->>UI: render map + feed
```

---

## 6. Memory ownership

```mermaid
flowchart TB
  MainOwns[main owns]
  MainOwns --> Player
  MainOwns --> FusionEng[Fusion]
  MainOwns --> Bus
  MainOwns --> Http

  Player -->|reads files| DataDir[data/]
  Player -->|calls| FusionEng
  Http -->|borrows| Player
  Http -->|borrows| Bus
  Bus -->|callback| Http
```

No hidden globals in domain modules. `main` may keep a single `App` context for timer callbacks.

---

## 7. Alert rules

| Code | Severity | Condition |
|------|----------|-----------|
| `JAMMING` | high | median C/N0 &lt; 25 dB-Hz and ≥2 receivers lost fix |
| `SPOOFING_SIGNAL` | critical | OSNMA fail and/or PVT jump from surveyed &gt; 50 m |
| `AIS_SPOOF` | critical | AIS position with no SAR detection within 500 m |
| `SAR_DARK` | medium | SAR detection with no AIS within 500 m |
| `CLEAR` | info | layers consistent |

**Trust score:** start 100; −25 jam; −40 spoof; −35 AIS spoof; −10 dark; clamp 0…100.

---

## 8. Data flow on the wire

```mermaid
flowchart LR
  Files[JSON on disk] --> C[C scenario + fusion]
  C --> REST[GET /api/state]
  C --> WS[WS /ws tick/alert]
  REST --> UI[Browser]
  WS --> UI
  UI --> Map[MapLibre layers]
  UI --> Alerts[Alert + evidence panel]
```

- Coordinates: WGS84 lon/lat  
- Time: ISO-8601 UTC  
- UI language: **English** (CASSINI jury)

---

## 9. Demo AOI

**Port of Gdańsk**

- bbox: `[18.55, 54.35, 18.85, 54.50]`
- receivers: `rx-north-breakwater`, `rx-vts-tower`, `rx-inner-basin`

### Scenarios

| ID | What happens | Expected alerts |
|----|--------------|-----------------|
| `01_normal` | All layers agree | trust ≥ 90 |
| `02_jamming` | C/N0 collapse, fix lost | `JAMMING` |
| `03_ais_spoof` | Ghost AIS, no SAR match | `AIS_SPOOF` |
| `04_coordinated` | OSNMA fail + jump + ghost | `SPOOFING_SIGNAL` + `AIS_SPOOF` |

---

## 10. Repository layout

```text
project/
├── CMakeLists.txt
├── README.md
├── docs/           # this documentation
├── include/anchor/ # public headers
├── src/            # C sources
├── third_party/    # cJSON, mongoose
├── data/           # AOI + scenarios
├── web/            # static operator UI
└── tests/          # C unit tests
```

---

## 11. Build & run

```bash
cd project
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/anchor-server --data ./data --web ./web --port 8080
```

Open `http://localhost:8080` → select scenario → Run.
