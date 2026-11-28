const AnchorAPI = (() => {
  async function getJSON(url) {
    const res = await fetch(url);
    if (!res.ok) throw new Error(`${url} -> ${res.status}`);
    return res.json();
  }

  async function post(url, body) {
    const res = await fetch(url, {
      method: "POST",
      headers: body ? { "Content-Type": "application/json" } : undefined,
      body: body ? JSON.stringify(body) : undefined,
    });
    if (!res.ok) throw new Error(`${url} -> ${res.status}`);
    return res.json();
  }

  function connectWS(onMessage) {
    const proto = location.protocol === "https:" ? "wss" : "ws";
    const ws = new WebSocket(`${proto}://${location.host}/ws`);
    ws.onmessage = (ev) => {
      try {
        onMessage(JSON.parse(ev.data));
      } catch (e) {
        console.warn("WS parse error", e);
      }
    };
    ws.onclose = () => setTimeout(() => connectWS(onMessage), 1500);
    return ws;
  }

  return {
    site: () => getJSON("/api/site"),
    sites: () => getJSON("/api/sites"),
    selectSite: (id) => post(`/api/sites/${id}/select`),
    scenarios: () => getJSON("/api/scenarios"),
    state: () => getJSON("/api/state"),
    start: (id) => post(`/api/scenarios/${id}/start`),
    stop: () => post("/api/scenarios/stop"),
    setSpeed: (speed) => post("/api/speed", { speed }),
    getSpeed: () => getJSON("/api/speed"),
    incident: () => getJSON("/api/incident"),
    archiveIncident: () => post("/api/incident/archive"),
    connectWS,
  };
})();
