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
    evidence().innerHTML = `
      <div class="evidence-grid">
        <div class="evidence-block">
          <h3>Galileo</h3>
          <ul>
            <li>Median C/N0: ${ev.median_cn0 ?? "—"} dB-Hz</li>
            <li>OSNMA failed: ${ev.osnma_failed ? "yes" : "no"}</li>
          </ul>
        </div>
        <div class="evidence-block">
          <h3>AIS</h3>
          <ul>
            <li>MMSI: ${ev.mmsi || "—"}</li>
            <li>Reported: ${alert.lat?.toFixed?.(4) ?? "—"}, ${alert.lon?.toFixed?.(4) ?? "—"}</li>
          </ul>
        </div>
        <div class="evidence-block">
          <h3>Copernicus Sentinel-1</h3>
          <ul>
            <li>Nearest detection: ${
              ev.nearest_sar_m == null || ev.nearest_sar_m < 0
                ? "n/a"
                : `${Math.round(ev.nearest_sar_m)} m`
            }</li>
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
