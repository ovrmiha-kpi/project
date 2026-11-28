const AnchorAPI = (() => {
  async function getJSON(url) {
    const res = await fetch(url);
    if (!res.ok) throw new Error(`${url} -> ${res.status}`);
    return res.json();
  }

  async function post(url) {
    const res = await fetch(url, { method: "POST" });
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
    scenarios: () => getJSON("/api/scenarios"),
    state: () => getJSON("/api/state"),
    start: (id) => post(`/api/scenarios/${id}/start`),
    stop: () => post("/api/scenarios/stop"),
    incident: () => getJSON("/api/incident"),
    connectWS,
  };
})();
