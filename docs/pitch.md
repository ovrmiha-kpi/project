# ANCHOR — Pitch (90 seconds)

## Problem

Ports trust GNSS and AIS blindly. Jamming and spoofing are rising near conflict zones. Operators see tracks — not trust.

## Insight

One sensor layer is not enough. Integrity requires cross-check.

## Solution

ANCHOR fuses:

1. **Galileo** integrity (C/N0, fix, OSNMA-style flags, PVT jumps)
2. **AIS** claimed positions
3. **Copernicus Sentinel-1** independent vessel detections

Disagreement → cyber alert + evidence + recommended action.

## Demo

Run the coordinated attack scenario on Port of Gdańsk → trust score drops → `SPOOFING_SIGNAL` + `AIS_SPOOF` with three-layer evidence.

## EU Space

- Galileo for authenticated navigation integrity
- Copernicus SAR as independent ground truth

## Next

Live AIS, real OSNMA receivers, more ports, coastal radar integration.
