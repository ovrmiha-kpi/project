# ANCHOR

**Authenticated Navigation Cross-check for Harbor Operations Resilience**

CASSINI Challenge 1 — cybersecurity for space-based strategic enablers.

ANCHOR is an early-warning service for ports. It fuses:

1. **Galileo** receiver integrity (C/N0, fix, OSNMA flags, PVT jump)
2. **AIS** vessel reports
3. **Copernicus Sentinel-1** SAR vessel detections

When layers disagree, it raises cyber alerts with evidence and recommended actions.

---

## Docs (diagrams & architecture)

| Doc | Content |
|-----|---------|
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Problem, solution, modules, tick flow |
| [docs/DIAGRAMS.md](docs/DIAGRAMS.md) | Mermaid diagrams (context, pipeline, decision tree) |
| [docs/MODULE_MAP.md](docs/MODULE_MAP.md) | File interactions & class-style map |
| [docs/API.md](docs/API.md) | REST + WebSocket contract |
| [docs/PITCH.md](docs/PITCH.md) | 90s jury pitch |
| [docs/REAL_WORLD.md](docs/REAL_WORLD.md) | Official doctrine → product mapping |

---

## Stack

| Layer | Tech |
|-------|------|
| Core | **C17** (fusion, scenarios, HTTP/WS) |
| HTTP | mongoose (vendored) |
| JSON | cJSON (vendored) |
| UI | static HTML/JS + MapLibre (thin view) |
| Build | CMake |

All alert logic runs in C. The browser only renders.

---

## Build (Windows)

### Option A — gcc (MinGW)

```powershell
cd project
# adjust gcc path if needed
gcc -std=c17 -O2 -Iinclude -Ithird_party/cjson -Ithird_party/mongoose `
  -o build/anchor-server.exe `
  src/*.c third_party/cjson/cJSON.c third_party/mongoose/mongoose.c -lws2_32
```

Or with make: `make` (uses `Makefile`).

### Option B — CMake

```powershell
cd project
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Binary: `build\anchor-server.exe` (or `build\Release\anchor-server.exe` with MSVC).

---

## Run

From the `project/` directory (so relative `data/` and `web/` resolve):

```powershell
.\build\anchor-server.exe --data .\data --web .\web --port 8080
```

Open **http://localhost:8080**

1. Pick a scenario (Normal / Jamming / Ghost vessel / Coordinated attack)
2. Click **Run**
3. Watch trust score, map layers, and alert evidence

---

## Tests

```powershell
cmake --build build --config Release --target anchor-tests
.\build\Release\anchor-tests.exe
```

---

## Layout

```text
project/
├── docs/           architecture & diagrams
├── include/anchor/ public headers
├── src/            C sources
├── third_party/    cJSON, mongoose
├── data/           AOI + scenarios (Gdansk)
├── web/            operator UI
└── tests/          unit tests
```
