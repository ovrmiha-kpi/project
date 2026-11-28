(async function boot() {
  const trustEl = document.getElementById("trust-badge");
  const trustVal = document.getElementById("trust-value");
  const tickLabel = document.getElementById("tick-label");
  const progressBar = document.getElementById("progress-bar");
  const siteName = document.getElementById("site-name");
  const siteAuthority = document.getElementById("site-authority");
  const select = document.getElementById("scenario-select");
  const siteSelect = document.getElementById("site-select");
  const speedSelect = document.getElementById("speed-select");
  const phaseEl = document.getElementById("phase-banner");
  const storyText = document.getElementById("story-text");
  const fleetList = document.getElementById("fleet-list");
  const opsPanel = document.getElementById("ops-panel");
  const contactsPanel = document.getElementById("contacts-panel");
  const checklistPanel = document.getElementById("checklist-panel");

  let currentSite = null;
  let lastPlaybookKey = "";

  const STORIES = {
    "01_normal": "Normal ops: AIS tracks match Sentinel-1 detections. Galileo receivers stay authenticated.",
    "02_jamming": "Coastal jammer: C/N0+AGC collapse and fixes are lost. Ships still move on AIS — navigation integrity is degraded.",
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
    const running = Boolean(state.running);
    const codes = (state.alerts_active || []).map((a) => a.code);

    // Спочатку відрізняємо зупинений програвач від активної атаки.
    if (!running) {
      phaseEl.dataset.phase = "idle";
      if (!state.scenario_id) {
        phaseEl.textContent = "STANDBY";
      } else if (Number(state.duration_s) > 0 && Number(state.t) >= Number(state.duration_s)) {
        phaseEl.textContent = "ENDED";
      } else {
        phaseEl.textContent = "STOPPED";
      }
      return;
    }

    if (codes.includes("SPOOFING_SIGNAL") || codes.includes("AIS_SPOOF")) {
      phaseEl.dataset.phase = "spoof";
      phaseEl.textContent = "SPOOF DETECTED";
    } else if (codes.includes("JAMMING")) {
      phaseEl.dataset.phase = "jam";
      phaseEl.textContent = "JAMMING";
    } else {
      phaseEl.dataset.phase = "ok";
      phaseEl.textContent = "INTEGRITY OK";
    }
  }

  function checklistKey(siteId, scenarioId) {
    return `anchor-checklist:${siteId || "site"}:${scenarioId || "none"}`;
  }

  function loadChecks(key) {
    try {
      return JSON.parse(localStorage.getItem(key) || "{}");
    } catch {
      return {};
    }
  }

  function saveChecks(key, obj) {
    localStorage.setItem(key, JSON.stringify(obj));
  }

  function renderChecklist(state) {
    const pb = state.ops?.playbook || [];
    if (!pb.length) {
      checklistPanel.innerHTML = "";
      lastPlaybookKey = "";
      return;
    }
    const key = checklistKey(currentSite?.aoi_id, state.scenario_id);
    if (key !== lastPlaybookKey) lastPlaybookKey = key;
    const saved = loadChecks(key);
    checklistPanel.innerHTML = `
      <div class="ops-playbook">
        <h3>Operator checklist</h3>
        <div class="check-list">
          ${pb
            .map((step, i) => {
              const id = `c${i}`;
              const checked = saved[id] ? "checked" : "";
              return `<label class="check-item"><input type="checkbox" data-cid="${id}" ${checked}/> <span>${i + 1}. ${step}</span></label>`;
            })
            .join("")}
        </div>
      </div>`;
    checklistPanel.querySelectorAll("input[type=checkbox]").forEach((el) => {
      el.addEventListener("change", () => {
        const obj = loadChecks(key);
        obj[el.dataset.cid] = el.checked;
        saveChecks(key, obj);
      });
    });
  }

  function renderContacts(site) {
    const contacts = site?.contacts || [];
    if (!contacts.length) {
      contactsPanel.innerHTML = "";
      return;
    }
    contactsPanel.innerHTML = `
      <div class="ops-zone">
        <h3>Escalation contacts</h3>
        <ul>
          ${contacts
            .map(
              (c) =>
                `<li><strong>${c.role}</strong> — ${c.name}<br/><span class="mono">${c.channel}</span></li>`
            )
            .join("")}
        </ul>
      </div>`;
  }

  function renderOps(state) {
    const ops = state.ops;
    if (!ops || (!ops.interference_active && !(ops.playbook || []).length)) {
      opsPanel.innerHTML =
        '<p class="muted">No active interference response. Monitoring Galileo C/N0+AGC, OSNMA, AIS and Sentinel-1.</p>';
      checklistPanel.innerHTML = "";
      return;
    }
    const zone = ops.zone || {};
    const risk = ops.vessels_at_risk || [];
    opsPanel.innerHTML = `
      <div class="ops-zone">
        <h3>Estimated RFI zone</h3>
        <div class="mono">${
          ops.interference_active
            ? `${zone.lat?.toFixed?.(4)}, ${zone.lon?.toFixed?.(4)} · r≈${Math.round(zone.radius_m || 0)} m`
            : "n/a"
        }</div>
        <div class="muted" style="margin-top:0.35rem">${zone.method || ""} · median AGC ${
      ops.median_agc?.toFixed?.(1) ?? "—"
    } dB</div>
      </div>
      <div class="ops-risk">
        <h3>Vessels at risk (${risk.length})</h3>
        <ul>${
          risk.length
            ? risk.map((r) => `<li><strong>${r.name || r.mmsi}</strong> — ${r.reason}</li>`).join("")
            : "<li>None listed</li>"
        }</ul>
      </div>
      <div class="muted" style="font-size:0.78rem">${ops.doctrine_refs || ""}</div>`;
    renderChecklist(state);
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
            <div class="ship-meta">${s.mmsi} · ${Number(s.sog_kn || 0).toFixed(1)} kn · ${Math.round(
          s.cog_deg || 0
        )}°</div>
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

  async function refreshSiteUi(site) {
    currentSite = site;
    siteName.textContent = site.name || "Port site";
    siteAuthority.textContent = site.authority
      ? `${site.authority} · ${site.country || ""}`
      : "Galileo · AIS · Copernicus Sentinel-1";
    renderContacts(site);
    if (site.center_lon != null) AnchorMap.setCenter(site.center_lon, site.center_lat, 11.8);
  }

  const site = await AnchorAPI.site();
  AnchorMap.init([site.center_lon || 18.7, site.center_lat || 54.4]);
  await refreshSiteUi(site);

  const sites = await AnchorAPI.sites();
  siteSelect.innerHTML = (sites.sites || [])
    .map(
      (s) =>
        `<option value="${s.id}" ${s.id === site.aoi_id ? "selected" : ""}>${s.name}</option>`
    )
    .join("");

  const scenarios = await AnchorAPI.scenarios();
  select.innerHTML = (scenarios.scenarios || [])
    .map((s) => `<option value="${s.id}">${s.name} (${s.duration_s}s)</option>`)
    .join("");
  select.value = "04_coordinated";

  await AnchorAPI.setSpeed(Number(speedSelect.value));

  async function startSelected() {
    AnchorMap.resetTrails();
    const id = select.value;
    storyText.textContent = STORIES[id] || storyText.textContent;
    await AnchorAPI.setSpeed(Number(speedSelect.value));
    await AnchorAPI.start(id);
    // Синхронізуємо індикатор одразу, не чекаючи наступного WS-тику.
    applyState(await AnchorAPI.state());
  }

  siteSelect.onchange = async () => {
    await AnchorAPI.stop();
    const res = await AnchorAPI.selectSite(siteSelect.value);
    const fresh = await AnchorAPI.site();
    await refreshSiteUi(fresh);
    AnchorMap.resetTrails();
    applyState(await AnchorAPI.state());
    storyText.textContent = `Site switched to ${res.name}. Run a scenario to validate integrity for this port.`;
  };

  speedSelect.onchange = async () => {
    await AnchorAPI.setSpeed(Number(speedSelect.value));
  };

  document.getElementById("btn-run").onclick = startSelected;
  document.getElementById("btn-stop").onclick = async () => {
    await AnchorAPI.stop();
    // Залишаємо докази на екрані, але явно показуємо STOPPED.
    applyState(await AnchorAPI.state());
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

  document.getElementById("btn-archive").onclick = async () => {
    const res = await AnchorAPI.archiveIncident();
    storyText.textContent = `Incident archived on server: ${res.path}`;
  };

  ["ais", "trails", "sar", "gnss", "alerts", "zone"].forEach((name) => {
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
      storyText.textContent = "Scenario finished. Archive the incident or run another profile.";
    }
  });

  try {
    applyState(await AnchorAPI.state());
  } catch (_) {
    /* idle */
  }
})();
