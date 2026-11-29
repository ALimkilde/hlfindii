// The Leaflet map: base maps, lines, areas and rectangle drawing.

const L = window.L;

// Base maps; add aerial photos here later.
const BASE_MAPS = {
  OpenStreetMap: () => L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
    maxZoom: 19,
    attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> contributors',
  }),
};

export const OVERLAY_COLOR = '#111';
const SELECTION_COLOR = '#00c8ff';
const SPOT_MARKERS_BELOW_ZOOM = 14;   // zoomed further out, each area also gets a marker

export class MapView {
  // handlers: { selectLine(line), selectOrphan(mark), removeArea(area) }
  constructor(element, handlers) {
    this.handlers = handlers;
    this.map = L.map(element, { preferCanvas: true }).setView([55.6, 11.8], 9);

    const bases = Object.fromEntries(Object.entries(BASE_MAPS).map(([name, make]) => [name, make()]));
    Object.values(bases)[0].addTo(this.map);
    L.control.layers(bases).addTo(this.map);
    L.control.scale({ imperial: false }).addTo(this.map);

    this.areaLayer = L.layerGroup().addTo(this.map);
    this.orphanLayer = L.layerGroup().addTo(this.map);
    this.lineLayer = L.layerGroup().addTo(this.map);
    this.overlayLayer = L.layerGroup().addTo(this.map);
    this.selectionLayer = L.layerGroup().addTo(this.map);
    this.spotLayer = L.layerGroup();
    const toggleSpots = () => {
      if (this.map.getZoom() < SPOT_MARKERS_BELOW_ZOOM) this.spotLayer.addTo(this.map);
      else this.spotLayer.remove();
    };
    this.map.on('zoomend', toggleSpots);
    toggleSpots();
  }

  // lines: visible database lines; overlay: visible search-result lines;
  // color(line): stroke colour; spots: [{lines (best first), color, label}] areas to mark when
  // zoomed out; selected: the selected line or mark (or null).
  render({ lines, overlay, color, spots, orphans, areas, selected }) {
    // Canvas draws in the order layers are added: the selection halo goes first, under the lines.
    this.selectionLayer.clearLayers();
    const ends = selected ? [[selected.lat1, selected.lon1], [selected.lat2, selected.lon2]] : null;
    if (ends) L.polyline(ends, { color: SELECTION_COLOR, weight: 11, opacity: 0.8, interactive: false }).addTo(this.selectionLayer);

    this.lineLayer.clearLayers();
    for (const l of lines) this.#addLine(this.lineLayer, l, { color: color(l), weight: 3 });

    this.overlayLayer.clearLayers();
    for (const l of overlay) this.#addLine(this.overlayLayer, l, { color: OVERLAY_COLOR, weight: 2 });

    this.orphanLayer.clearLayers();
    for (const m of orphans) {
      L.polyline([[m.lat1, m.lon1], [m.lat2, m.lon2]], { color: '#666', weight: 2, dashArray: '4 4' })
        .bindTooltip('Marked spot, not in the current data')
        .on('click', () => this.handlers.selectOrphan(m))
        .addTo(this.orphanLayer);
    }

    this.areaLayer.clearLayers();
    for (const a of areas) {
      const popup = document.createElement('div');
      popup.innerHTML = `<b>Rejected area</b><br>${escapeHtml(a.note || '')}<br>`;
      const del = document.createElement('button');
      del.textContent = 'Remove';
      del.onclick = () => this.handlers.removeArea(a);
      popup.append(del);
      L.rectangle([[a.south, a.west], [a.north, a.east]], { color: '#d00', weight: 1, fillOpacity: 0.12 })
        .bindPopup(popup)
        .addTo(this.areaLayer);
    }

    if (ends) for (const p of ends) L.circleMarker(p, { radius: 5, color: '#000', weight: 2, fillColor: '#fff', fillOpacity: 1, interactive: false }).addTo(this.selectionLayer);

    this.spotLayer.clearLayers();
    for (const spot of spots) {
      const best = spot.lines[0];
      L.circleMarker([best.mid_lat, best.mid_lon], { radius: 8, color: '#fff', weight: 2, fillColor: spot.color, fillOpacity: 1 })
        .bindTooltip(spot.label)
        .on('click', () => this.fitLines(spot.lines))
        .addTo(this.spotLayer);
    }
  }

  // Call after the map's size changes (e.g. a side pane opens).
  resize() {
    this.map.invalidateSize();
  }

  fitLines(lines) {
    if (!lines.length) return;
    const b = L.latLngBounds(lines.flatMap((l) => [[l.lat1, l.lon1], [l.lat2, l.lon2]]));
    this.map.fitBounds(b, { padding: [20, 20], maxZoom: 17 });
  }

  zoomTo(line) {
    const b = L.latLngBounds([[line.lat1, line.lon1], [line.lat2, line.lon2]]);
    this.map.fitBounds(b, { padding: [80, 80], maxZoom: 17 });
  }

  // Lets the user drag a rectangle; calls onDone({south, west, north, east})
  // or onDone(null) if cancelled with Escape. Returns a cancel function.
  drawRectangle(onDone) {
    const map = this.map;
    const container = map.getContainer();
    map.dragging.disable();
    container.classList.add('drawing');
    let start = null, rect = null;

    const finish = (bounds) => {
      map.off('mousedown', down).off('mousemove', move).off('mouseup', up);
      document.removeEventListener('keydown', key);
      map.dragging.enable();
      container.classList.remove('drawing');
      if (rect) rect.remove();
      onDone(bounds);
    };
    const down = (e) => {
      start = e.latlng;
      rect = L.rectangle([start, start], { color: '#333', weight: 1, dashArray: '4 4', fillOpacity: 0.05 }).addTo(map);
    };
    const move = (e) => { if (rect) rect.setBounds([start, e.latlng]); };
    const up = (e) => {
      if (!start) return;
      const b = L.latLngBounds(start, e.latlng);
      finish({ south: b.getSouth(), west: b.getWest(), north: b.getNorth(), east: b.getEast() });
    };
    const key = (e) => { if (e.key === 'Escape') finish(null); };

    map.on('mousedown', down).on('mousemove', move).on('mouseup', up);
    document.addEventListener('keydown', key);
    return () => finish(null);
  }

  #addLine(layer, line, style) {
    L.polyline([[line.lat1, line.lon1], [line.lat2, line.lon2]], style)
      .on('click', () => this.handlers.selectLine(line))
      .addTo(layer);
  }
}

export function escapeHtml(s) {
  return String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);
}
