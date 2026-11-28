# ANCHOR — HTTP / WebSocket API

Base URL: `http://localhost:8080`

All JSON uses UTF-8. Coordinates are WGS84 (`lon`, `lat`).

---

## REST

### `GET /health`

```json
{ "status": "ok", "service": "anchor-server" }
```

### `GET /api/site`

AOI metadata, surveyed receivers, current trust score.

```json
{
  "aoi_id": "gdansk",
  "name": "Port of Gdańsk",
  "bbox": [18.55, 54.35, 18.85, 54.50],
  "center": [18.70, 54.40],
  "trust_score": 100,
  "receivers": [
    { "id": "rx-vts-tower", "lat": 54.39, "lon": 18.68, "role": "VTS reference" }
  ]
}
```

### `GET /api/scenarios`

```json
{
  "scenarios": [
    { "id": "01_normal", "name": "Normal traffic", "duration_s": 60 },
    { "id": "02_jamming", "name": "Coastal jammer", "duration_s": 60 },
    { "id": "03_ais_spoof", "name": "Ghost vessel", "duration_s": 90 },
    { "id": "04_coordinated", "name": "Coordinated attack", "duration_s": 120 }
  ]
}
```

### `POST /api/scenarios/{id}/start`

Starts replay. Body optional `{}`.

```json
{ "ok": true, "scenario_id": "02_jamming" }
```

### `POST /api/scenarios/stop`

```json
{ "ok": true }
```

### `GET /api/state`

Full tick snapshot (same shape as WS `tick`).

```json
{
  "scenario_id": "03_ais_spoof",
  "t": 42,
  "trust_score": 55,
  "gnss": [],
  "ais": [],
  "sar": [],
  "alerts_active": []
}
```

### `GET /api/alerts`

```json
{
  "active": [ { "alert_id": "alrt-...", "code": "AIS_SPOOF", "severity": "critical" } ],
  "recent": []
}
```

### Static files

`GET /` and `GET /css/*`, `GET /js/*` served from `web/`.

---

## WebSocket `WS /ws`

Server → client:

**Tick**

```json
{
  "type": "tick",
  "t": 15,
  "scenario_id": "02_jamming",
  "state": { "trust_score": 75, "gnss": [], "ais": [], "sar": [], "alerts_active": [] }
}
```

**Alert**

```json
{
  "type": "alert",
  "alert": {
    "alert_id": "alrt-02-0001",
    "code": "JAMMING",
    "severity": "high",
    "title": "GNSS jamming detected",
    "summary": "Median C/N0 below threshold; multiple receivers lost fix.",
    "lat": 54.39,
    "lon": 18.68,
    "evidence": {
      "median_cn0": 18.2,
      "osnma_failed": false,
      "mmsi": "",
      "nearest_sar_m": -1
    },
    "recommended_actions": [
      "Switch critical ops to holdover / visual navigation",
      "Notify VTS supervisor"
    ],
    "confidence": 0.9
  }
}
```

**Ended**

```json
{ "type": "scenario_ended", "scenario_id": "02_jamming" }
```

---

## Alert codes

| code | severity |
|------|----------|
| `JAMMING` | high |
| `SPOOFING_SIGNAL` | critical |
| `AIS_SPOOF` | critical |
| `SAR_DARK` | medium |
| `INTEGRITY_DEGRADED` | medium |
| `CLEAR` | info |
