# ANCHOR

**Authenticated Navigation Cross-check for Harbor Operations Resilience**

Early-warning service for European ports. Fuses **Galileo** integrity, **AIS** vessel tracks, and **Copernicus Sentinel-1** detections to flag GNSS jamming, spoofing, and AIS manipulation.

Built for the [CASSINI Hackathon](https://www.cassini.eu/) — Challenge 1: cybersecurity & resilience of space-enabled critical services.

## Problem

Ports rely on GNSS (Galileo/GPS) and AIS for navigation and situational awareness. In contested regions, jamming and spoofing are rising. Operators see coordinates — but cannot quickly tell whether they can be trusted.

## Solution

ANCHOR cross-checks three independent layers every tick:

| Layer | Role |
|-------|------|
| Galileo receivers | Signal health, C/N0, OSNMA-style authenticity, PVT jumps |
| AIS | What vessels claim about their position |
| Sentinel-1 | What the satellite physically sees on the water |

When layers disagree → cyber alert with evidence and recommended actions for VTS / port authority.

## Demo AOI

Port of **Gdańsk** approach channel (Poland).

## Stack

- `frontend/` — Next.js + MapLibre + TypeScript
- `backend/` — FastAPI + Pydantic + WebSocket
- `data/` — AOI GeoJSON + replay scenarios (no API keys required for demo)

## Scenarios

1. **Normal** — all layers agree  
2. **Coastal jammer** — GNSS integrity collapses, AIS still alive  
3. **AIS spoof** — ghost vessel, no SAR corroboration  
4. **Coordinated** — OSNMA fail + AIS spoof + trust crash  

## Quick start

```bash
# Backend
cd backend
python -m venv .venv
.venv\Scripts\activate          # Windows
pip install -r requirements.txt
uvicorn app.main:app --reload --port 8000

# Frontend (new terminal)
cd frontend
npm install
npm run dev
```

Open [http://localhost:3000](http://localhost:3000), pick a scenario, hit **Run**.

## Status

Initial scaffold — fusion engine, demo data, and operator dashboard coming next.

## License

MIT
