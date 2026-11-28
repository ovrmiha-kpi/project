const AnchorAlerts = (() => {
  const feed = () => document.getElementById("alert-feed");
  const evidence = () => document.getElementById("evidence");
  let onSelect = null;

  function renderList(alerts) {
    const el = feed();
    if (!el) return;
    if (!alerts || !alerts.length) {
      el.innerHTML = '<p class="muted">No active alerts — integrity looks consistent.</p>';
      return;
    }
    el.innerHTML = alerts
      .map(
        (a) => `
      <article class="alert-card ${a.severity || "info"}" data-id="${a.alert_id}">
        <div class="alert-code">${a.code} · ${a.severity}</div>
        <div class="alert-title">${a.title}</div>
        <p class="alert-summary">${a.summary || ""}</p>
      </article>`
      )
      .join("");

    el.querySelectorAll(".alert-card").forEach((card) => {
      card.addEventListener("click", () => {
        const alert = alerts.find((x) => x.alert_id === card.dataset.id);
        if (alert) select(alert);
      });
    });
  }

  function select(alert) {
    const ev = alert.evidence || {};
    const actions = alert.recommended_actions || [];
    const isGnss = ["JAMMING", "SPOOFING_SIGNAL", "INTEGRITY_DEGRADED"].includes(alert.code);
    const isAis = alert.code === "AIS_SPOOF";
    const isDark = alert.code === "SAR_DARK";

    // У JSON для нерелевантних полів backend використовує 0 — це не вимір.
    const cn0 = isGnss && Number.isFinite(ev.median_cn0)
      ? `${ev.median_cn0} dB-Hz` : "n/a";
    const osnma = alert.code === "SPOOFING_SIGNAL"
      ? (ev.osnma_failed ? "yes" : "no") : "n/a";
    const reported = isAis && Number.isFinite(alert.lat) && Number.isFinite(alert.lon)
      ? `${alert.lat.toFixed(4)}, ${alert.lon.toFixed(4)}` : "n/a";
    const nearest = isAis && Number.isFinite(ev.nearest_sar_m) && ev.nearest_sar_m >= 0
      ? `${Math.round(ev.nearest_sar_m)} m` : "n/a";

    evidence().innerHTML = `
      <div class="evidence-grid">
        <div class="evidence-block">
          <h3>Galileo</h3>
          <ul>
            <li>Median C/N0: ${cn0}</li>
            <li>OSNMA failed: ${osnma}</li>
          </ul>
        </div>
        <div class="evidence-block">
          <h3>AIS</h3>
          <ul>
            <li>MMSI: ${isAis ? (ev.mmsi || "—") : "n/a"}</li>
            <li>Reported AIS position: ${reported}</li>
          </ul>
        </div>
        <div class="evidence-block">
          <h3>Copernicus Sentinel-1</h3>
          <ul>
            <li>Nearest detection: ${nearest}</li>
            ${isDark ? "<li>SAR detection without nearby AIS match</li>" : ""}
          </ul>
        </div>
      </div>
      <div class="actions evidence-block">
        <h3>Recommended actions</h3>
        <ul>${actions.map((x) => `<li>${x}</li>`).join("") || "<li>None</li>"}</ul>
      </div>`;
    if (onSelect) onSelect(alert);
  }

  function showShip(ship) {
    evidence().innerHTML = `
      <div class="evidence-block">
        <h3>Vessel</h3>
        <ul>
          <li>${ship.name} (${ship.mmsi})</li>
          <li>Role: ${ship.role || "trusted"}</li>
          <li>SOG ${ship.sog_kn ?? "—"} kn · COG ${ship.cog_deg ?? "—"}°</li>
          <li>${ship.lat?.toFixed?.(5)}, ${ship.lon?.toFixed?.(5)}</li>
        </ul>
      </div>`;
  }

  function setOnSelect(fn) {
    onSelect = fn;
  }

  return { renderList, select, showShip, setOnSelect };
})();
