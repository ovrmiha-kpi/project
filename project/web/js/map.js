const AnchorMap = (() => {
  let map;
  let ready = false;
  let pendingState = null;
  const trails = new Map();
  const htmlMarkers = new Map(); // key -> maplibregl.Marker
  const empty = { type: "FeatureCollection", features: [] };

  function shipImage(color) {
    const c = document.createElement("canvas");
    c.width = 64;
    c.height = 64;
    const ctx = c.getContext("2d");
    ctx.translate(32, 32);
    ctx.fillStyle = color;
    ctx.strokeStyle = "#041018";
    ctx.lineWidth = 3;
    ctx.beginPath();
    ctx.moveTo(0, -22);
    ctx.lineTo(14, 18);
    ctx.lineTo(0, 10);
    ctx.lineTo(-14, 18);
    ctx.closePath();
    ctx.fill();
    ctx.stroke();
    return c;
  }

  function makeDotEl(color, label, kind) {
    const el = document.createElement("div");
    el.className = `map-marker map-marker-${kind || "dot"}`;
    el.innerHTML = `<span class="map-dot" style="background:${color}"></span><span class="map-label">${label || ""}</span>`;
    return el;
  }

  function clearHtmlMarkers(prefix) {
    for (const [key, marker] of htmlMarkers.entries()) {
      if (!prefix || key.startsWith(prefix)) {
        marker.remove();
        htmlMarkers.delete(key);
      }
    }
  }

  function upsertMarker(key, lon, lat, el) {
    if (lon == null || lat == null || Number.isNaN(lon) || Number.isNaN(lat)) return;
    let marker = htmlMarkers.get(key);
    if (!marker) {
      marker = new maplibregl.Marker({ element: el, anchor: "bottom" }).setLngLat([lon, lat]).addTo(map);
      htmlMarkers.set(key, marker);
    } else {
      marker.setLngLat([lon, lat]);
      const node = marker.getElement();
      if (node && el.innerHTML) node.innerHTML = el.innerHTML;
      if (el.className) node.className = el.className;
    }
  }

  function init(center) {
    map = new maplibregl.Map({
      container: "map",
      style: {
        version: 8,
        sources: {
          basemap: {
            type: "raster",
            tiles: [
              "https://server.arcgisonline.com/ArcGIS/rest/services/Canvas/World_Dark_Gray_Base/MapServer/tile/{z}/{y}/{x}",
            ],
            tileSize: 256,
            attribution: "Esri — Dark Gray Canvas | MapLibre",
          },
        },
        layers: [{ id: "basemap", type: "raster", source: "basemap" }],
      },
      center: center || [18.7, 54.4],
      zoom: 12,
      pitch: 0,
      bearing: 0,
    });

    map.addControl(new maplibregl.NavigationControl({ visualizePitch: true }), "top-left");

    map.on("load", () => {
      try {
        map.addImage("ship-trusted", shipImage("#5ea1ff"));
        map.addImage("ship-ghost", shipImage("#ff4d6d"));
        map.addImage("ship-spoofed", shipImage("#ff7a59"));
      } catch (e) {
        console.warn("ship icons failed", e);
      }

      map.addSource("trails", { type: "geojson", data: empty });
      map.addSource("zone", { type: "geojson", data: empty });
      map.addSource("gnss", { type: "geojson", data: empty });
      map.addSource("ais", { type: "geojson", data: empty });
      map.addSource("sar", { type: "geojson", data: empty });
      map.addSource("alerts", { type: "geojson", data: empty });
      map.addSource("links", { type: "geojson", data: empty });

      map.addLayer({
        id: "zone-fill",
        type: "fill",
        source: "zone",
        paint: { "fill-color": "#ff4d6d", "fill-opacity": 0.18 },
      });
      map.addLayer({
        id: "zone-outline",
        type: "line",
        source: "zone",
        paint: { "line-color": "#ff4d6d", "line-width": 2.5, "line-dasharray": [2, 1.2] },
      });
      map.addLayer({
        id: "trails-line",
        type: "line",
        source: "trails",
        paint: {
          "line-color": [
            "match",
            ["get", "role"],
            "ghost",
            "#ff4d6d",
            "spoofed",
            "#ff7a59",
            "#5ea1ff",
          ],
          "line-width": 3,
          "line-opacity": 0.9,
        },
      });
      map.addLayer({
        id: "links-line",
        type: "line",
        source: "links",
        paint: {
          "line-color": "#ffb020",
          "line-width": 2.5,
          "line-dasharray": [1.4, 1.2],
          "line-opacity": 0.95,
        },
      });

      /* Always-visible circle fallbacks */
      map.addLayer({
        id: "gnss-circle",
        type: "circle",
        source: "gnss",
        paint: {
          "circle-radius": 11,
          "circle-color": [
            "case",
            ["<", ["get", "cn0"], 25],
            "#ffb020",
            ["==", ["get", "osnma"], "FAILED"],
            "#ff4d6d",
            "#2ad4c5",
          ],
          "circle-stroke-width": 2,
          "circle-stroke-color": "#ffffff",
        },
      });
      map.addLayer({
        id: "sar-circle",
        type: "circle",
        source: "sar",
        paint: {
          "circle-radius": 9,
          "circle-color": "#ffb020",
          "circle-stroke-width": 2,
          "circle-stroke-color": "#ffffff",
        },
      });
      map.addLayer({
        id: "ais-circle",
        type: "circle",
        source: "ais",
        paint: {
          "circle-radius": 10,
          "circle-color": [
            "match",
            ["get", "role"],
            "ghost",
            "#ff4d6d",
            "spoofed",
            "#ff7a59",
            "#5ea1ff",
          ],
          "circle-stroke-width": 2,
          "circle-stroke-color": "#ffffff",
        },
      });
      map.addLayer({
        id: "alerts-circle",
        type: "circle",
        source: "alerts",
        paint: {
          "circle-radius": 18,
          "circle-color": "#ff4d6d",
          "circle-opacity": 0.25,
          "circle-stroke-width": 2,
          "circle-stroke-color": "#ff4d6d",
        },
      });

      if (map.hasImage("ship-trusted")) {
        map.addLayer({
          id: "ais-symbol",
          type: "symbol",
          source: "ais",
          layout: {
            "icon-image": [
              "match",
              ["get", "role"],
              "ghost",
              "ship-ghost",
              "spoofed",
              "ship-spoofed",
              "ship-trusted",
            ],
            "icon-size": 0.6,
            "icon-rotate": ["get", "cog"],
            "icon-rotation-alignment": "map",
            "icon-allow-overlap": true,
          },
        });
      }

      ready = true;
      if (pendingState) {
        setState(pendingState);
        pendingState = null;
      }
    });

    map.on("error", (e) => console.warn("map error", e && e.error));

    return map;
  }

  function fc(points, propsFn) {
    return {
      type: "FeatureCollection",
      features: (points || [])
        .filter((p) => p && p.lon != null && p.lat != null)
        .map((p, i) => ({
          type: "Feature",
          geometry: { type: "Point", coordinates: [Number(p.lon), Number(p.lat)] },
          properties: propsFn ? propsFn(p, i) : {},
        })),
    };
  }

  function updateTrails(ais) {
    (ais || []).forEach((a) => {
      if (!a.mmsi) return;
      const arr = trails.get(a.mmsi) || [];
      const last = arr[arr.length - 1];
      if (!last || last[0] !== a.lon || last[1] !== a.lat) {
        arr.push([Number(a.lon), Number(a.lat)]);
        if (arr.length > 80) arr.shift();
      }
      trails.set(a.mmsi, arr);
    });
    const features = [];
    for (const [mmsi, coords] of trails.entries()) {
      if (coords.length < 2) continue;
      const ship = (ais || []).find((x) => x.mmsi === mmsi);
      features.push({
        type: "Feature",
        geometry: { type: "LineString", coordinates: coords },
        properties: { mmsi, role: ship?.role || "trusted" },
      });
    }
    return { type: "FeatureCollection", features };
  }

  function mismatchLinks(ais, sar) {
    const features = [];
    (ais || []).forEach((a) => {
      if (a.role !== "spoofed") return;
      let best = null;
      let bestD = Infinity;
      (sar || []).forEach((s) => {
        const d = Math.hypot(a.lat - s.lat, a.lon - s.lon);
        if (d < bestD) {
          bestD = d;
          best = s;
        }
      });
      if (best) {
        features.push({
          type: "Feature",
          geometry: {
            type: "LineString",
            coordinates: [
              [Number(a.lon), Number(a.lat)],
              [Number(best.lon), Number(best.lat)],
            ],
          },
          properties: { kind: "mismatch" },
        });
      }
    });
    return { type: "FeatureCollection", features };
  }

  function syncHtmlMarkers(state) {
    const seen = new Set();
    (state.ais || []).forEach((a) => {
      const role = a.role || "trusted";
      const color = role === "ghost" || role === "spoofed" ? "#ff4d6d" : "#5ea1ff";
      const key = `ais:${a.mmsi}`;
      seen.add(key);
      upsertMarker(key, Number(a.lon), Number(a.lat), makeDotEl(color, a.name || a.mmsi, role));
    });
    (state.gnss || []).forEach((g) => {
      const key = `gnss:${g.receiver_id}`;
      seen.add(key);
      const bad = g.osnma_status === "FAILED" || (g.cn0_avg_dbhz != null && g.cn0_avg_dbhz < 25);
      upsertMarker(
        key,
        Number(g.lon),
        Number(g.lat),
        makeDotEl(bad ? "#ffb020" : "#2ad4c5", g.receiver_id.replace("rx-", ""), "gnss")
      );
    });
    (state.sar || []).forEach((s, i) => {
      const key = `sar:${s.detection_id || i}`;
      seen.add(key);
      upsertMarker(key, Number(s.lon), Number(s.lat), makeDotEl("#ffb020", "S1", "sar"));
    });
    for (const key of [...htmlMarkers.keys()]) {
      if (!seen.has(key)) {
        htmlMarkers.get(key).remove();
        htmlMarkers.delete(key);
      }
    }
  }

  function resetTrails() {
    trails.clear();
    clearHtmlMarkers();
  }

  function circlePolygon(lon, lat, radiusM, steps = 64) {
    const coords = [];
    const latRad = (lat * Math.PI) / 180;
    const mPerDegLat = 111320;
    const mPerDegLon = 111320 * Math.cos(latRad);
    for (let i = 0; i <= steps; i++) {
      const a = (i / steps) * Math.PI * 2;
      coords.push([
        lon + (radiusM * Math.sin(a)) / mPerDegLon,
        lat + (radiusM * Math.cos(a)) / mPerDegLat,
      ]);
    }
    return {
      type: "FeatureCollection",
      features: [
        {
          type: "Feature",
          geometry: { type: "Polygon", coordinates: [coords] },
          properties: {},
        },
      ],
    };
  }

  function fitToState(state) {
    const pts = [];
    (state.ais || []).forEach((p) => pts.push([Number(p.lon), Number(p.lat)]));
    (state.gnss || []).forEach((p) => pts.push([Number(p.lon), Number(p.lat)]));
    (state.sar || []).forEach((p) => pts.push([Number(p.lon), Number(p.lat)]));
    if (pts.length < 1) return;
    if (pts.length === 1) {
      map.easeTo({ center: pts[0], zoom: 12.5, duration: 400 });
      return;
    }
    const bounds = pts.reduce(
      (b, c) => b.extend(c),
      new maplibregl.LngLatBounds(pts[0], pts[0])
    );
    map.fitBounds(bounds, { padding: 70, maxZoom: 13, duration: 450 });
  }

  let didFit = false;

  function setState(state) {
    if (!map) return;
    if (!ready) {
      pendingState = state;
      return;
    }
    const ops = state.ops || {};
    const zone = ops.zone || {};
    try {
      if (ops.interference_active && zone.lat != null && zone.lon != null && zone.radius_m) {
        map.getSource("zone").setData(circlePolygon(Number(zone.lon), Number(zone.lat), Number(zone.radius_m)));
      } else {
        map.getSource("zone").setData(empty);
      }
      map.getSource("gnss").setData(
        fc(state.gnss, (g) => ({
          id: g.receiver_id,
          cn0: g.cn0_avg_dbhz,
          osnma: g.osnma_status,
        }))
      );
      map.getSource("ais").setData(
        fc(state.ais, (a) => ({
          mmsi: a.mmsi,
          name: a.name,
          role: a.role || "trusted",
          cog: a.cog_deg || 0,
          sog: a.sog_kn || 0,
        }))
      );
      map.getSource("sar").setData(
        fc(state.sar, (s) => ({ id: s.detection_id, conf: s.confidence }))
      );
      map.getSource("alerts").setData(
        fc(state.alerts_active, (a) => ({ code: a.code, severity: a.severity }))
      );
      map.getSource("trails").setData(updateTrails(state.ais));
      map.getSource("links").setData(mismatchLinks(state.ais, state.sar));
      syncHtmlMarkers(state);
      if (!didFit && ((state.ais && state.ais.length) || (state.gnss && state.gnss.length))) {
        fitToState(state);
        didFit = true;
      }
    } catch (e) {
      console.warn("setState failed", e);
    }
  }

  function setLayerVisible(id, visible) {
    if (!map || !ready) return;
    const vis = visible ? "visible" : "none";
    const mapping = {
      ais: ["ais-circle", "ais-symbol"],
      trails: ["trails-line", "links-line"],
      sar: ["sar-circle"],
      gnss: ["gnss-circle"],
      alerts: ["alerts-circle"],
      zone: ["zone-fill", "zone-outline"],
    };
    (mapping[id] || []).forEach((layer) => {
      if (map.getLayer(layer)) map.setLayoutProperty(layer, "visibility", vis);
    });
    /* HTML markers follow AIS/GNSS/SAR toggles roughly */
    if (id === "ais") {
      for (const [key, marker] of htmlMarkers.entries()) {
        if (key.startsWith("ais:")) marker.getElement().style.display = visible ? "" : "none";
      }
    }
    if (id === "gnss") {
      for (const [key, marker] of htmlMarkers.entries()) {
        if (key.startsWith("gnss:")) marker.getElement().style.display = visible ? "" : "none";
      }
    }
    if (id === "sar") {
      for (const [key, marker] of htmlMarkers.entries()) {
        if (key.startsWith("sar:")) marker.getElement().style.display = visible ? "" : "none";
      }
    }
  }

  function flyTo(lon, lat, zoom = 13.4) {
    if (!map) return;
    map.flyTo({ center: [Number(lon), Number(lat)], zoom, speed: 0.7, pitch: 0 });
  }

  function setCenter(lon, lat, zoom = 12) {
    if (!map) return;
    didFit = false;
    map.jumpTo({ center: [Number(lon), Number(lat)], zoom, pitch: 0, bearing: 0 });
  }

  function resetTrailsAndFit() {
    resetTrails();
    didFit = false;
  }

  return {
    init,
    setState,
    setLayerVisible,
    flyTo,
    resetTrails: resetTrailsAndFit,
    setCenter,
  };
})();
