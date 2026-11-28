#!/usr/bin/env python3
"""Generate dense AIS motion scenarios for ANCHOR demo."""
from __future__ import annotations

import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCEN = ROOT / "data" / "scenarios"

RX_HEALTHY = [
    {
        "receiver_id": "rx-north-breakwater",
        "lat": 54.41,
        "lon": 18.72,
        "fix_status": 3,
        "cn0_avg_dbhz": 41.0,
        "agc_db": 42.0,
        "osnma_status": "AUTHENTICATED",
        "pvt_jump_m": 0.2,
    },
    {
        "receiver_id": "rx-vts-tower",
        "lat": 54.39,
        "lon": 18.68,
        "fix_status": 3,
        "cn0_avg_dbhz": 40.5,
        "agc_db": 41.5,
        "osnma_status": "AUTHENTICATED",
        "pvt_jump_m": 0.2,
    },
    {
        "receiver_id": "rx-inner-basin",
        "lat": 54.38,
        "lon": 18.66,
        "fix_status": 3,
        "cn0_avg_dbhz": 39.8,
        "agc_db": 41.0,
        "osnma_status": "AUTHENTICATED",
        "pvt_jump_m": 0.3,
    },
]


def move(lat: float, lon: float, cog_deg: float, sog_kn: float, dt_s: float) -> tuple[float, float]:
    dist_m = sog_kn * 0.514444 * dt_s
    rad = math.radians(cog_deg)
    dlat = (dist_m * math.cos(rad)) / 111320.0
    dlon = (dist_m * math.sin(rad)) / (111320.0 * math.cos(math.radians(lat)))
    return lat + dlat, lon + dlon


class Ship:
    def __init__(self, mmsi: str, name: str, lat: float, lon: float, sog: float, cog: float, role: str = "trusted"):
        self.mmsi = mmsi
        self.name = name
        self.lat = lat
        self.lon = lon
        self.sog = sog
        self.cog = cog
        self.role = role
        self.true_lat = lat
        self.true_lon = lon

    def step(self, dt: float = 1.0) -> None:
        self.true_lat, self.true_lon = move(self.true_lat, self.true_lon, self.cog, self.sog, dt)
        if self.role == "trusted":
            self.lat, self.lon = self.true_lat, self.true_lon

    def as_ais(self) -> dict:
        return {
            "mmsi": self.mmsi,
            "name": self.name,
            "lat": round(self.lat, 6),
            "lon": round(self.lon, 6),
            "sog_kn": round(self.sog, 2),
            "cog_deg": round(self.cog, 1),
            "role": self.role,
        }

    def as_sar(self, idx: int) -> dict:
        return {
            "detection_id": f"s1-{idx:03d}",
            "scene_id": "S1A_IW_GRDH_DEMO",
            "lat": round(self.true_lat, 6),
            "lon": round(self.true_lon, 6),
            "length_m_est": 120,
            "confidence": 0.9,
        }


def jam_rx(t: int) -> list[dict]:
    if t < 12:
        return [dict(x) for x in RX_HEALTHY]
    out = []
    # Stronger RFI near harbour mouth receiver
    severity = {
        "rx-north-breakwater": (14.0, 18.0),
        "rx-vts-tower": (17.0, 22.0),
        "rx-inner-basin": (20.0, 26.0),
    }
    for x in RX_HEALTHY:
        y = dict(x)
        cn0, agc = severity.get(x["receiver_id"], (18.0, 22.0))
        y["fix_status"] = 0
        y["cn0_avg_dbhz"] = cn0
        y["agc_db"] = agc
        y["osnma_status"] = "UNKNOWN"
        y["pvt_jump_m"] = 0.0
        out.append(y)
    return out


def spoof_rx(t: int) -> list[dict]:
    if t < 10:
        return [dict(x) for x in RX_HEALTHY]
    out = []
    for i, x in enumerate(RX_HEALTHY):
        y = dict(x)
        if i < 2:
            y["lat"] = x["lat"] + 0.0028
            y["lon"] = x["lon"] + 0.0038
            y["osnma_status"] = "FAILED"
            y["pvt_jump_m"] = 240.0 if i == 0 else 190.0
            y["cn0_avg_dbhz"] = 43.0
            y["agc_db"] = 24.0  # spoofing: strong fake signal => AGC down, CN0 up
        else:
            y["osnma_status"] = "UNAUTHENTICATED"
            y["pvt_jump_m"] = 10.0
            y["agc_db"] = 30.0
        out.append(y)
    return out


def sar_for_trusted(ships: list[Ship]) -> list[dict]:
    out = []
    for i, s in enumerate(ships):
        if s.role == "trusted":
            out.append(s.as_sar(i + 1))
        else:
            # still emit SAR at physical truth if ship has true position
            out.append(s.as_sar(i + 1))
    return out


def write_scenario(path: Path, scenario_id: str, name: str, duration: int, frames: list[dict]) -> None:
    obj = {
        "scenario_id": scenario_id,
        "name": name,
        "duration_s": duration,
        "tick_s": 1,
        "timeline": frames,
    }
    path.write_text(json.dumps(obj, indent=2), encoding="utf-8")
    print(f"wrote {path.name} ({len(frames)} frames)")


def fleet_base() -> list[Ship]:
    return [
        Ship("261000123", "BALTIC STAR", 54.425, 18.705, 9.5, 175, "trusted"),
        Ship("261000456", "GDYNIA WAVE", 54.392, 18.678, 6.2, 95, "trusted"),
        Ship("261000789", "PORT PILOT 2", 54.415, 18.735, 4.0, 220, "trusted"),
        Ship("261000321", "ORE CARRIER N", 54.430, 18.745, 7.5, 200, "trusted"),
    ]


def gen_normal() -> None:
    ships = fleet_base()
    frames = []
    for t in range(0, 61):
        if t > 0:
            for s in ships:
                s.step(1.0)
                if s.mmsi == "261000456":
                    s.cog = (s.cog + 0.5) % 360
                if s.mmsi == "261000789":
                    s.cog = (s.cog - 0.35) % 360
        frames.append(
            {
                "t": t,
                "gnss": [dict(x) for x in RX_HEALTHY],
                "ais": [s.as_ais() for s in ships],
                "sar": sar_for_trusted(ships),
            }
        )
    write_scenario(SCEN / "01_normal.json", "01_normal", "Normal traffic", 60, frames)


def gen_jamming() -> None:
    ships = fleet_base()[:3]
    frames = []
    for t in range(0, 61):
        if t > 0:
            for s in ships:
                s.sog = 8.5 if t < 12 else 5.0
                s.step(1.0)
        frames.append(
            {
                "t": t,
                "gnss": jam_rx(t),
                "ais": [s.as_ais() for s in ships],
                "sar": sar_for_trusted(ships),
            }
        )
    write_scenario(SCEN / "02_jamming.json", "02_jamming", "Coastal jammer", 60, frames)


def gen_ais_spoof() -> None:
    ships = fleet_base()[:2]
    ghost = Ship("261000999", "UNKNOWN CRAFT", 54.408, 18.718, 11.0, 170, "ghost")
    frames = []
    for t in range(0, 91):
        if t > 0:
            for s in ships:
                s.step(1.0)
            if t >= 18:
                ghost.step(1.0)
                ghost.cog = 170 + math.sin(t / 7.0) * 10
        ais = [s.as_ais() for s in ships]
        if t >= 18:
            ais.append(ghost.as_ais())
        # SAR only for physical ships — ghost has no SAR echo
        frames.append(
            {
                "t": t,
                "gnss": [dict(x) for x in RX_HEALTHY],
                "ais": ais,
                "sar": sar_for_trusted(ships),
            }
        )
    write_scenario(SCEN / "03_ais_spoof.json", "03_ais_spoof", "Ghost vessel", 90, frames)


def gen_coordinated() -> None:
    ships = fleet_base()[:2]
    ghost = Ship("261000999", "UNKNOWN CRAFT", 54.418, 18.738, 13.0, 155, "ghost")
    frames = []
    for t in range(0, 121):
        if t > 0:
            for s in ships:
                s.step(1.0)
            if t >= 22:
                ghost.step(1.0)

        ais = []
        for s in ships:
            a = s.as_ais()
            if t >= 22 and s.mmsi == "261000123":
                # AIS claims false position; SAR stays on true track
                a["lat"] = round(s.true_lat + 0.011, 6)
                a["lon"] = round(s.true_lon + 0.014, 6)
                a["role"] = "spoofed"
                a["name"] = "BALTIC STAR"
            ais.append(a)
        if t >= 22:
            ais.append(ghost.as_ais())

        # SAR follows physical truth of trusted ships only
        sar = []
        for i, s in enumerate(ships):
            sar.append(
                {
                    "detection_id": f"s1-{i+1:03d}",
                    "scene_id": "S1A_IW_GRDH_DEMO",
                    "lat": round(s.true_lat, 6),
                    "lon": round(s.true_lon, 6),
                    "length_m_est": 140,
                    "confidence": 0.9,
                }
            )

        frames.append({"t": t, "gnss": spoof_rx(t), "ais": ais, "sar": sar})
    write_scenario(SCEN / "04_coordinated.json", "04_coordinated", "Coordinated attack", 120, frames)


def main() -> None:
    SCEN.mkdir(parents=True, exist_ok=True)
    gen_normal()
    gen_jamming()
    gen_ais_spoof()
    gen_coordinated()
    index = {
        "scenarios": [
            {"id": "01_normal", "name": "Normal traffic", "duration_s": 60},
            {"id": "02_jamming", "name": "Coastal jammer", "duration_s": 60},
            {"id": "03_ais_spoof", "name": "Ghost vessel", "duration_s": 90},
            {"id": "04_coordinated", "name": "Coordinated attack", "duration_s": 120},
        ]
    }
    (SCEN / "index.json").write_text(json.dumps(index, indent=2), encoding="utf-8")
    print("done")


if __name__ == "__main__":
    main()
