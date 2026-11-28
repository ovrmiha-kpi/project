# ANCHOR — Diagrams

All diagrams use Mermaid (render in GitHub / VS Code / Cursor).

---

## System context

```mermaid
C4Context
  title ANCHOR system context
  Person(ops, "Port / VTS operator")
  System(anchor, "ANCHOR", "GNSS integrity early-warning")
  System_Ext(gal, "Galileo receivers", "Integrity telemetry")
  System_Ext(ais, "AIS feed", "Vessel reports")
  System_Ext(s1, "Copernicus Sentinel-1", "SAR detections")

  Rel(ops, anchor, "Watches alerts / map")
  Rel(gal, anchor, "GnssSample stream")
  Rel(ais, anchor, "AisReport stream")
  Rel(s1, anchor, "SarDetection frames")
```

---

## End-to-end data pipeline

```mermaid
flowchart TB
  subgraph ingest [Ingest / Demo]
    TL[Scenario timeline JSON]
    SARF[SAR GeoJSON frames]
  end

  subgraph compute [C compute]
    SP[ScenarioPlayer]
    FU[FusionEngine]
    RU[RuleBoard]
  end

  subgraph publish [Publish]
    ST[SiteState]
    AL[Alert stream]
    HV[HTTP + WebSocket]
  end

  subgraph present [Present]
    MAP[MapLibre map]
    AF[Alert feed]
    EV[Evidence panel]
  end

  TL --> SP
  SARF --> SP
  SP --> FU --> RU --> ST
  RU --> AL
  ST --> HV
  AL --> HV
  HV --> MAP
  HV --> AF
  AF --> EV
```

---

## Alert decision tree

```mermaid
flowchart TD
  Start[New tick] --> Jam{median C/N0 less than 25 and fix lost?}
  Jam -->|yes| A1[Alert JAMMING]
  Jam -->|no| Spoof{OSNMA fail or PVT jump greater than 50m?}
  Spoof -->|yes| A2[Alert SPOOFING_SIGNAL]
  Spoof -->|no| Match[Match each AIS to nearest SAR]
  Match --> Ghost{nearest SAR greater than 500m?}
  Ghost -->|yes| A3[Alert AIS_SPOOF]
  Ghost -->|no| Dark[Match each SAR to nearest AIS]
  Dark --> DarkQ{nearest AIS greater than 500m?}
  DarkQ -->|yes| A4[Alert SAR_DARK]
  DarkQ -->|no| Ok[Trust high / CLEAR]
  A1 --> Trust[Update trust score]
  A2 --> Trust
  A3 --> Trust
  A4 --> Trust
  Ok --> Trust
```

---

## Component deployment (local demo)

```mermaid
flowchart LR
  subgraph host [Operator laptop]
    Bin[anchor-server.exe]
    Data[(data/)]
    Web[(web/)]
    Chrome[Browser localhost:8080]
  end

  Data --> Bin
  Web --> Bin
  Chrome -->|HTTP/WS| Bin
```

---

## Scenario state machine

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Loading: load(id)
  Loading --> Ready: JSON parsed
  Ready --> Running: start()
  Running --> Running: tick++
  Running --> Ended: t >= duration
  Running --> Idle: stop()
  Ended --> Idle: stop() or auto-reset
  Ready --> Idle: stop()
```
