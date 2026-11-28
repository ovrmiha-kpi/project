const AnchorMap = (() => {
  let map;
  let ready = false;
  const trails = new Map(); // mmsi -> [[lon,lat], ...]
  const empty = { type: "FeatureCollection", features: [] };

  function shipImage(color) {
    const c = document.createElement("canvas");
    c.width = 64;
    c.height = 64;
    const ctx = c.getContext("2d");
    ctx.clearRect(0, 0, 64, 64);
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

  function init(center) {
    map = new maplibregl.Map({
      container: "map",
      style: {
        version: 8,
        glyphs: "https://demotiles.maplibre.org/font/{fontstack}/{range}.pbf",
        sources: {
          basemap: {
            type: "raster",
            tiles: [
              "https://server.arcgisonline.com/ArcGIS/rest/services/Canvas/World_Dark_Gray_Base/MapServer/tile/{z}/{y}/{x}",
            ],
            tileSize: 256,
            attribution: "Esri · Dark Gray Canvas",
          },
        },
        layers: [{ id: "basemap", type: "raster", source: "basemap" }],
      },
      center: center || [18.7, 54.4],
      zoom: 11.8,
      pitch: 35,
      bearing: -18,
    });

    map.addControl(new maplibregl.NavigationControl({ visualizePitch: true }), "top-left");

    map.on("load", () => {
      map.addImage("ship-trusted", shipImage("#5ea1ff"));
      map.addImage("ship-ghost", shipImage("#ff4d6d"));
      map.addImage("ship-spoofed", shipImage("#ff7a59"));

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
        paint: {
          "fill-color": "#ff4d6d",
          "fill-opacity": 0.12,
        },
      });
      map.addLayer({
        id: "zone-outline",
        type: "line",
        source: "zone",
        paint: {
          "line-color": "#ff4d6d",
          "line-width": 2,
          "line-dasharray": [2, 1.5],
        },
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
          "line-width": 2.4,
          "line-opacity": 0.75,
        },
      });

      map.addLayer({
        id: "links-line",
        type: "line",
        source: "links",
        paint: {
          "line-color": "#ffb020",
          "line-width": 2,
          "line-dasharray": [1.5, 1.5],
          "line-opacity": 0.85,
        },
      });

      map.addLayer({
        id: "gnss-circle",
        type: "circle",
        source: "gnss",
        paint: {
          "circle-radius": 9,
          "circle-color": [
            "case",
            ["<", ["get", "cn0"], 25],
            "#ffb020",
            ["==", ["get", "osnma"], "FAILED"],
            "#ff4d6d",
            "#2ad4c5",
          ],
          "circle-stroke-width": 2,
          "circle-stroke-color": "#041018",
        },
      });

      map.addLayer({
        id: "sar-circle",
        type: "circle",
        source: "sar",
        paint: {
          "circle-radius": 7,
          "circle-color": "#ffb020",
          "circle-opacity": 0.9,
          "circle-stroke-width": 1.5,
          "circle-stroke-color": "#3a2500",
        },
      });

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
          "icon-size": 0.55,
          "icon-rotate": ["get", "cog"],
          "icon-rotation-alignment": "map",
          "icon-allow-overlap": true,
          "text-field": ["get", "name"],
          "text-font": ["Open Sans Regular", "Arial Unicode MS Regular"],
          "text-offset": [0, 1.6],
          "text-size": 11,
          "text-optional": true,
        },
        paint: {
          "text-color": "#d7e7f5",
          "text-halo-color": "#041018",
          "text-halo-width": 1.2,
        },
      });

      map.addLayer({
        id: "alerts-circle",
        type: "circle",
        source: "alerts",
        paint: {
          "circle-radius": 16,
          "circle-color": "#ff4d6d",
          "circle-opacity": 0.22,
          "circle-stroke-width": 2,
          "circle-stroke-color": "#ff4d6d",
        },
      });

      ready = true;
    });

    return map;
  }

  function fc(points, propsFn) {
    return {
      type: "FeatureCollection",
      features: (points || []).map((p, i) => ({
        type: "Feature",
        geometry: { type: "Point", coordinates: [p.lon, p.lat] },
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
        arr.push([a.lon, a.lat]);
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
      if (a.role !== "spoofed" && a.role !== "ghost") return;
      // link spoofed AIS to nearest SAR if any (visual "claimed vs seen")
      let best = null;
      let bestD = Infinity;
      (sar || []).forEach((s) => {
        const d = Math.hypot(a.lat - s.lat, a.lon - s.lon);
        if (d < bestD) {
          bestD = d;
          best = s;
        }
      });
      if (best && a.role === "spoofed") {
        features.push({
          type: "Feature",
          geometry: {
            type: "LineString",
            coordinates: [
              [a.lon, a.lat],
              [best.lon, best.lat],
            ],
          },
          properties: { kind: "mismatch" },
        });
      }
    });
    return { type: "FeatureCollection", features };
  }

  function resetTrails() {
    trails.clear();
  }

  function circlePolygon(lon, lat, radiusM, steps = 64) {
    const coords = [];
    const latRad = (lat * Math.PI) / 180;
    const mPerDegLat = 111320;
    const mPerDegLon = 111320 * Math.cos(latRad);
    for (let i = 0; i <= steps; i++) {
      const a = (i / steps) * Math.PI * 2;
      coords.push([lon + (radiusM * Math.sin(a)) / mPerDegLon, lat + (radiusM * Math.cos(a)) / mPerDegLat]);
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

  function setState(state) {
    if (!map || !ready) return;
    const ops = state.ops || {};
    const zone = ops.zone || {};
    if (ops.interference_active && zone.lat != null && zone.lon != null && zone.radius_m) {
      map.getSource("zone").setData(circlePolygon(zone.lon, zone.lat, zone.radius_m));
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
  }

  function setLayerVisible(id, visible) {
    if (!map || !ready) return;
    const vis = visible ? "visible" : "none";
    const mapping = {
      ais: ["ais-symbol"],
      trails: ["trails-line", "links-line"],
      sar: ["sar-circle"],
      gnss: ["gnss-circle"],
      alerts: ["alerts-circle"],
    };
    (mapping[id] || []).forEach((layer) => {
      if (map.getLayer(layer)) map.setLayoutProperty(layer, "visibility", vis);
    });
  }

  function flyTo(lon, lat) {
    if (!map) return;
    map.flyTo({ center: [lon, lat], zoom: 13.4, speed: 0.7, pitch: 45 });
  }

  return { init, setState, setLayerVisible, flyTo, resetTrails };
})();
