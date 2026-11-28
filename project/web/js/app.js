(async function boot() {
  const trustEl = document.getElementById("trust-badge");
  const trustVal = document.getElementById("trust-value");
  const tickLabel = document.getElementById("tick-label");
  const progressBar = document.getElementById("progress-bar");
  const siteName = document.getElementById("site-name");
  const select = document.getElementById("scenario-select");
  const phaseEl = document.getElementById("phase-banner");
  const storyText = document.getElementById("story-text");
  const fleetList = document.getElementById("fleet-list");
  const opsPanel = document.getElementById("ops-panel");

  const STORIES = {
    "01_normal": "Normal ops: AIS tracks match Sentinel-1 detections. Galileo receivers stay authenticated.",
    "02_jamming": "Coastal jammer: C/N0 collapses and fixes are lost. Ships still move on AIS — navigation integrity is degraded.",
    "03_ais_spoof": "Ghost vessel appears on AIS with no SAR echo. ANCHOR flags the track as untrusted.",
    "04_coordinated": "Coordinated attack: OSNMA fails, receiver PVT jumps, and AIS positions diverge from Sentinel-1 truth.",
  };

  function setTrust(score) {
    trustVal.textContent = String(score);
    let level = "ok";
    if (score < 50) level = "bad";
    else if (score < 80) level = "warn";
    trustEl.dataset.level = level;
  }

  function setPhase(state) {
    const codes = (state.alerts_active || []).map((a) => a.code);
    if (codes.includes("SPOOFING_SIGNAL") || codes.includes("AIS_SPOOF")) {
      phaseEl.dataset.phase = "spoof";
      phaseEl.textContent = "SPOOF DETECTED";
    } else if (codes.includes("JAMMING")) {
      phaseEl.dataset.phase = "jam";
      phaseEl.textContent = "JAMMING";
    } else if (state.running) {
      phaseEl.dataset.phase = "ok";
      phaseEl.textContent = "INTEGRITY OK";
    } else {
      phaseEl.dataset.phase = "idle";
      phaseEl.textContent = "STANDBY";
    }
  }

  function renderOps(state) {
    const ops = state.ops;
    if (!ops || (!ops.interference_active && !(ops.playbook || []).length)) {
      opsPanel.innerHTML =
        '<p class="muted">No active interference response. System monitors Galileo C/N0+AGC, OSNMA, AIS and Sentinel-1.</p>';
      return;
    }
    const zone = ops.zone || {};
    const risk = ops.vessels_at_risk || [];
    const pb = ops.playbook || [];
    opsPanel.innerHTML = `
      <div class="ops-zone">
        <h3>Estimated RFI zone</h3>
        <div class="mono">${ops.interference_active ? `${zone.lat?.toFixed?.(4)}, ${zone.lon?.toFixed?.(4)} · r≈${Math.round(zone.radius_m || 0)} m` : "n/a"}</div>
        <div class="muted" style="margin-top:0.35rem">${zone.method || ""} · median AGC ${ops.median_agc?.toFixed?.(1) ?? "—"} dB</div>
      </div>
      <div class="ops-risk">
        <h3>Vessels at risk (${risk.length})</h3>
        <ul>${
          risk.length
            ? risk.map((r) => `<li><strong>${r.name || r.mmsi}</strong> — ${r.reason}</li>`).join("")
            : "<li>None listed</li>"
        }</ul>
      </div>
      <div class="ops-playbook">
        <h3>Response playbook</h3>
        <ul>${pb.map((s) => `<li>${s}</li>`).join("")}</ul>
        <div class="muted" style="margin-top:0.45rem;font-size:0.78rem">${ops.doctrine_refs || ""}</div>
      </div>`;
  }

  function renderFleet(ais) {
    if (!ais || !ais.length) {
      fleetList.innerHTML = '<p class="muted">No vessels in scene.</p>';
      return;
    }
    fleetList.innerHTML = ais
      .map((s) => {
        const role = s.role || "trusted";
        return `
        <article class="ship-card ${role}" data-mmsi="${s.mmsi}">
          <div class="ship-icon">▲</div>
          <div>
            <div class="ship-name">${s.name}</div>
            <div class="ship-meta">${s.mmsi} · ${Number(s.sog_kn || 0).toFixed(1)} kn · ${Math.round(s.cog_deg || 0)}°</div>
          </div>
          <div class="ship-badge ${role}">${role}</div>
        </article>`;
      })
      .join("");

    fleetList.querySelectorAll(".ship-card").forEach((card) => {
      card.addEventListener("click", () => {
        const ship = ais.find((x) => x.mmsi === card.dataset.mmsi);
        if (!ship) return;
        AnchorAlerts.showShip(ship);
        AnchorMap.flyTo(ship.lon, ship.lat);
      });
    });
  }

  function applyState(state) {
    if (!state) return;
    setTrust(state.trust_score ?? 100);
    setPhase(state);
    const dur = state.duration_s || 1;
    const t = state.t || 0;
    tickLabel.textContent = `t=${t}/${dur}s`;
    progressBar.style.width = `${Math.min(100, (t / dur) * 100)}%`;
    if (state.scenario_id && STORIES[state.scenario_id]) {
      storyText.textContent = STORIES[state.scenario_id];
    }
    AnchorMap.setState(state);
    AnchorAlerts.renderList(state.alerts_active || []);
    renderFleet(state.ais || []);
    renderOps(state);
  }

  const site = await AnchorAPI.site();
  siteName.textContent = site.name || "Port site";
  AnchorMap.init([site.center_lon || 18.7, site.center_lat || 54.4]);

  const scenarios = await AnchorAPI.scenarios();
  select.innerHTML = (scenarios.scenarios || [])
    .map((s) => `<option value="${s.id}">${s.name} (${s.duration_s}s)</option>`)
    .join("");
  select.value = "04_coordinated";

  async function startSelected() {
    AnchorMap.resetTrails();
    const id = select.value;
    storyText.textContent = STORIES[id] || storyText.textContent;
    await AnchorAPI.start(id);
  }

  document.getElementById("btn-run").onclick = startSelected;
  document.getElementById("btn-stop").onclick = async () => {
    await AnchorAPI.stop();
    phaseEl.dataset.phase = "idle";
    phaseEl.textContent = "STANDBY";
  };
  document.getElementById("btn-demo").onclick = async () => {
    select.value = "04_coordinated";
    await startSelected();
  };

  document.getElementById("btn-export").onclick = async () => {
    const report = await AnchorAPI.incident();
    const blob = new Blob([JSON.stringify(report, null, 2)], { type: "application/json" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = `anchor-incident-${report.scenario_id || "report"}-t${report.t || 0}.json`;
    a.click();
    URL.revokeObjectURL(url);
  };

  ["ais", "trails", "sar", "gnss", "alerts"].forEach((name) => {
    const el = document.getElementById(`layer-${name}`);
    if (!el) return;
    el.addEventListener("change", (e) => AnchorMap.setLayerVisible(name, e.target.checked));
  });

  AnchorAlerts.setOnSelect((alert) => {
    if (alert.lon != null && alert.lat != null) AnchorMap.flyTo(alert.lon, alert.lat);
  });

  AnchorAPI.connectWS((msg) => {
    if (msg.type === "tick" && msg.state) applyState(msg.state);
    if (msg.type === "scenario_ended") {
      phaseEl.dataset.phase = "idle";
      phaseEl.textContent = "ENDED";
      storyText.textContent = "Scenario finished. Run again or try another attack profile.";
    }
  });

  try {
    applyState(await AnchorAPI.state());
  } catch (_) {
    /* idle */
  }
})();
