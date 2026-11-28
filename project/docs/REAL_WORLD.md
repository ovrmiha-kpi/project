# Why ANCHOR is not “just a simulator”

Official sources that shaped the operational layer:

| Source | What it requires | What ANCHOR does |
|--------|------------------|------------------|
| CASSINI Playbook Ch.1 | Detect/locate jamming/spoofing; early-warning; cyber recovery plan | Fusion alerts + CN0/AGC localization + playbook + incident export |
| EUSPA OSNMA | Authenticate Galileo nav data against spoofing | OSNMA fail flags in integrity rules |
| UK MGN 719 | Procedures for GNSS denied/degraded ops; verify with independent means | VTS response checklist; radar/visual cross-check steps |
| ANFR/DGITM maritime RFI guide | Detect, respond, **report** interference to authority | Exportable incident JSON for national RFI desk |
| Baltic/North Sea ministerial letter | GNSS + AIS integrity as maritime safety risk | AIS↔Sentinel-1 corroboration + untrusted MMSI marking |
| Romania/Frontex Black Sea pilot | Authenticated positioning + interference alerts in ops | Same product shape for port/VTS shore side |

## Real operator loop

1. Detect (C/N0 + AGC + OSNMA + AIS/SAR mismatch)
2. Locate approximate RFI source / denied zone
3. Identify vessels at risk
4. Execute doctrine-aligned playbook
5. Export incident package for authority / cyber desk

Demo scenarios prove the loop end-to-end. Live AIS/OSNMA receivers plug into the same C pipeline later.

## Operator-ready features now in product

- **Multi-site** ports (`Gdansk`, `Constanta`) with authority + escalation contacts
- **RFI zone localization** from receiver CN0/AGC weights
- **Doctrine playbook** + browser checklist (persisted per site/scenario)
- **Incident export + on-disk archive** (`data/incidents/`)
- **Replay speed control** for drills / contingency exercises
- Scenario fleet simulation to rehearse VTS response before live feeds arrive
