// Sidebar: filters, spot list, details panel, search form.
// Functions here only render and report user actions through callbacks.

import { areaKm2, colorFor, groupNearby } from './geo.js';
import { STATUSES } from './marks.js';
import { escapeHtml, OVERLAY_COLOR } from './mapview.js';

const $ = (id) => document.getElementById(id);

export const METRICS = {
  height: { label: 'Height', unit: 'm', digits: 1 },
  length: { label: 'Length', unit: 'm', digits: 0 },
  score: { label: 'Score', unit: '', digits: 2 },
  walkable_m: { label: 'Walkable', unit: 'm', digits: 0 },
  hmean: { label: 'hmean', unit: 'm', digits: 1 },
};

const fmt = (v, digits = 1) => (Number.isFinite(v) ? v.toFixed(digits) : '–');
const statusLabel = Object.fromEntries(STATUSES);

// --- Filters ----------------------------------------------------------------

export function initFilters(onChange) {
  for (const id of ['f-metric', 'f-color'])
    for (const [value, m] of Object.entries(METRICS)) $(id).add(new Option(m.label, value));
  // A colour range belongs to one metric. (This runs before onChange, which listens on the parent.)
  $('f-color').addEventListener('input', () => { $('f-color-min').value = $('f-color-max').value = ''; });

  const rating = $('f-rating');
  for (let i = 1; i <= 10; ++i) rating.add(new Option(`≥ ${i}`, i));

  const fs = $('f-status');
  for (const [value, label] of STATUSES) {
    const checked = value !== 'not_spot' ? 'checked' : '';
    fs.insertAdjacentHTML('beforeend', `<label class="check"><input type="checkbox" value="${value}" ${checked}> ${label}</label>`);
  }
  $('filters').addEventListener('input', onChange);
}

export function readFilters() {
  const num = (id) => {
    const v = $(id).value;
    return v === '' ? null : Number(v);
  };
  return {
    metric: $('f-metric').value,
    colorBy: $('f-color').value,
    colorMin: num('f-color-min'),
    colorMax: num('f-color-max'),
    lenMin: num('f-len-min'),
    lenMax: num('f-len-max'),
    height: num('f-height'),
    score: num('f-score'),
    walk: num('f-walk'),
    hmean: num('f-hmean'),
    rating: num('f-rating'),
    statuses: new Set([...$('f-status').querySelectorAll('input:checked')].map((i) => i.value)),
    hideRejected: $('f-areas').checked,
  };
}

// --- List and legend ----------------------------------------------------------

const MAX_AREAS = 100;        // areas in the list
const LINES_PER_AREA = 3;     // lines shown before "show all"
const expanded = new WeakSet();   // areas (by their best line) the user expanded

// groups: areas, each an array of lines sorted best first; the groups sorted
// by their best line. isOverlay(line): line comes from the area search.
export function renderList(groups, { metric, color, isOverlay, selected, marks, onSelect, onSelectArea, total }) {
  const nLines = groups.reduce((n, g) => n + g.length, 0);
  $('count').textContent = `${groups.length} areas · ${nLines} of ${total} lines` +
    (groups.length > MAX_AREAS ? ` (list: best ${MAX_AREAS} areas)` : '');
  const m = METRICS[metric];
  const list = $('list');
  list.replaceChildren();

  for (const group of groups.slice(0, MAX_AREAS)) {
    const best = group[0];
    const head = document.createElement('li');
    head.className = 'area';
    head.innerHTML = `<b>${fmt(best[metric], m.digits)} ${m.unit}</b>&nbsp;best · ${group.length} line${group.length > 1 ? 's' : ''}`;
    head.onclick = () => onSelectArea(group);
    list.append(head);

    const open = expanded.has(best);
    for (const line of open ? group : group.slice(0, LINES_PER_AREA)) {
      const mark = marks.find(line);
      const overlay = isOverlay(line);
      const li = document.createElement('li');
      li.className = 'line' + (line === selected ? ' selected' : '');
      li.innerHTML =
        `<span class="swatch" style="background:${overlay ? OVERLAY_COLOR : color(line)}"></span>` +
        `<span><b>${fmt(line[metric], m.digits)} ${m.unit}</b> · ${fmt(line.length, 0)} m long, ${fmt(line.height)} m high, score ${fmt(line.score, 2)}</span>` +
        (overlay ? '<span class="tag overlay">search</span>' : '') +
        (mark ? `<span class="tag">${escapeHtml(statusLabel[mark.status] ?? '')}${mark.rating ? ' ' + mark.rating : ''}</span>` : '');
      li.onclick = () => onSelect(line);
      list.append(li);
    }
    if (group.length > LINES_PER_AREA) {
      const more = document.createElement('li');
      more.className = 'line more';
      more.textContent = open ? 'show fewer' : `show all ${group.length}`;
      more.onclick = () => {
        if (open) expanded.delete(best);
        else expanded.add(best);
        renderList(groups, { metric, color, isOverlay, selected, marks, onSelect, onSelectArea, total });
      };
      list.append(more);
    }
  }
}

// range: {min, max} used for the colours; auto: the range of the data, shown
// as the placeholders of the colour range inputs.
export function renderLegend(metric, range, auto) {
  const m = METRICS[metric];
  $('f-color-min').placeholder = fmt(auto.min, m.digits);
  $('f-color-max').placeholder = fmt(auto.max, m.digits);
  const stops = [0, 0.25, 0.5, 0.75, 1].map(colorFor).join(', ');
  const lo = (range.min > auto.min ? '≤ ' : '') + fmt(range.min, m.digits);
  const hi = (range.max < auto.max ? '≥ ' : '') + fmt(range.max, m.digits);
  $('legend').innerHTML =
    `<div class="bar" style="background: linear-gradient(to right, ${stops})"></div>` +
    `<div class="labels"><span>${lo} ${m.unit}</span><span>${m.label}</span><span>${hi} ${m.unit}</span></div>`;
}

// --- Details --------------------------------------------------------------

// line may be null when showing a mark whose spot is not in the data.
export function renderDetails({ line, mark, overlay }, { onSave, onRemove, onClose }) {
  const el = $('spot-pane');
  el.hidden = false;
  const src = line ?? mark;
  const midLat = line ? line.mid_lat : (mark.lat1 + mark.lat2) / 2;
  const midLon = line ? line.mid_lon : (mark.lon1 + mark.lon2) / 2;

  const rows = line ? [
    ['Length', fmt(line.length, 0) + ' m'],
    ['Height (lower anchor above midpoint)', fmt(line.height) + ' m'],
    ['Score (walkable fraction)', fmt(line.score, 2)],
    ['Walkable length', fmt(line.walkable_m, 0) + ' m'],
    ['hmean (terrain / surface)', `${fmt(line.hmean_terrain)} / ${fmt(line.hmean_surface)} m`],
    ['Anchor heights', `${fmt(line.anchor1)} / ${fmt(line.anchor2)} m`],
    ['Rigging heights', `${fmt(line.rigging1)} / ${fmt(line.rigging2)} m`],
    ['Midpoint terrain', fmt(line.mid_terrain) + ' m'],
    ['Cluster', line.cluster >= 0 ? `${line.cluster} (best for ${line.best_for.join(', ') || '–'})` : 'not clustered'],
  ] : [['', 'This marked spot is not in the current data.']];

  el.innerHTML = `
    <h2>${overlay ? 'Search result' : line ? 'Spot' : 'Marked spot'} <button id="d-close" style="float:right">×</button></h2>
    <div id="d-profile" class="profile">Loading profile…</div>
    <table>${rows.map(([k, v]) => `<tr><td>${k}</td><td>${v}</td></tr>`).join('')}</table>
    <div class="links row">
      <a target="_blank" href="https://www.google.com/maps/search/?api=1&query=${midLat},${midLon}">Google Maps</a>
      <a target="_blank" href="https://www.google.com/maps/@${midLat},${midLon},400m/data=!3m1!1e3">Satellite</a>
      <a target="_blank" href="https://www.openstreetmap.org/?mlat=${midLat}&mlon=${midLon}#map=17/${midLat}/${midLon}">OSM</a>
    </div>
    <h2>Your mark</h2>
    <div class="row">
      <select id="d-status">${STATUSES.map(([v, l]) => `<option value="${v}">${l}</option>`).join('')}</select>
      <select id="d-rating"><option value="">no rating</option>${[...Array(10)].map((_, i) => `<option>${i + 1}</option>`).join('')}</select>
    </div>
    <textarea id="d-note" placeholder="Notes: access, anchors, who to ask…"></textarea>
    <div class="row">
      <button id="d-save">Save mark</button>
      ${mark ? '<button id="d-remove">Remove mark</button>' : ''}
      <span id="d-msg" class="muted"></span>
    </div>`;

  $('d-status').value = mark?.status ?? 'unchecked';
  $('d-rating').value = mark?.rating ?? '';
  $('d-note').value = mark?.note ?? '';
  $('d-close').onclick = onClose;
  $('d-save').onclick = () => onSave(src, {
    status: $('d-status').value,
    rating: $('d-rating').value === '' ? null : Number($('d-rating').value),
    note: $('d-note').value,
  });
  if (mark) $('d-remove').onclick = () => onRemove(mark);
}

export function hideDetails() {
  $('spot-pane').hidden = true;
}

export function detailsMessage(text, isError = false) {
  const el = $('d-msg');
  if (!el) return;
  el.textContent = text;
  el.className = isError ? 'error' : 'muted';
}

// --- Search form and overlay ------------------------------------------------

const SEARCH_SECTIONS = ['search', 'line_model', 'anchors', 'cluster'];

// config: the database's config (JSON from spots.json); values are prefilled from it.
export function renderSearchPanel(bounds, config, { onRun, onCancel }) {
  const el = $('search-panel');
  el.hidden = false;
  let html = `<h2>Search area</h2><div class="muted">≈ ${areaKm2(bounds).toFixed(2)} km² (max 25). Values are the database's; change any.</div>`;
  for (const section of SEARCH_SECTIONS) {
    html += `<h3>[${section}]</h3><div class="form">`;
    for (const [key, value] of Object.entries(config[section] ?? {})) {
      const id = `s-${section}-${key}`;
      if (typeof value === 'boolean') html += `<label>${key} <input id="${id}" type="checkbox" ${value ? 'checked' : ''}></label>`;
      else if (Array.isArray(value)) html += `<label>${key} <input id="${id}" type="text" value="${escapeHtml(value.join(', '))}"></label>`;
      else html += `<label>${key} <input id="${id}" type="number" step="any" value="${value}"></label>`;
    }
    html += '</div>';
  }
  html += `<div class="row" style="margin-top:8px"><button id="s-run">Run search</button><button id="s-cancel">Cancel</button>
           <span id="s-msg" class="muted"></span></div>`;
  el.innerHTML = html;

  // Only changed values are sent, as TOML overrides.
  const overrides = () => {
    let toml = '';
    for (const section of SEARCH_SECTIONS) {
      const lines = [];
      for (const [key, value] of Object.entries(config[section] ?? {})) {
        const input = $(`s-${section}-${key}`);
        let v;
        if (typeof value === 'boolean') v = input.checked;
        else if (Array.isArray(value)) {
          v = input.value.split(',').map((s) => s.trim()).filter(Boolean);
          if (value.every((x) => typeof x === 'number')) v = v.map(Number);
        }
        else v = Number(input.value);
        if (JSON.stringify(v) !== JSON.stringify(value)) lines.push(`${key} = ${tomlValue(v)}`);
      }
      if (lines.length) toml += `[${section}]\n${lines.join('\n')}\n`;
    }
    return toml;
  };

  $('s-run').onclick = () => onRun(overrides());
  $('s-cancel').onclick = onCancel;
}

function tomlValue(v) {
  if (Array.isArray(v)) return `[${v.map((s) => JSON.stringify(s)).join(', ')}]`;
  return String(v);
}

export function searchMessage(text, isError = false) {
  const el = $('s-msg');
  if (!el) return;
  el.textContent = text;
  el.className = isError ? 'error' : 'muted';
}

export function hideSearchPanel() {
  $('search-panel').hidden = true;
}

export function renderOverlayInfo(overlay, onClear) {
  const el = $('overlay-info');
  if (!overlay) {
    el.hidden = true;
    return;
  }
  el.hidden = false;
  const clustered = overlay.config.cluster.enabled;
  el.innerHTML = `<h2>Search result <span class="swatch" style="background:${OVERLAY_COLOR}"></span></h2>
    <div>${overlay.lines.length} lines ${clustered ? `(${overlay.stats.raw_lines} before clustering)` : '(not clustered)'},
    ${overlay.stats.wall_s.toFixed(1)} s</div>
    <button id="o-clear" style="margin-top:6px">Clear search result</button>`;
  $('o-clear').onclick = onClear;
}

export function setToolHint(text) {
  $('tool-hint').textContent = text;
}

export function renderRunInfo(data) {
  const a = data.config.area;
  const km2 = ((a.x_max - a.x_min) * (a.y_max - a.y_min)) / 1e6;
  $('run-info').textContent =
    `${data.lines.length} lines in ${groupNearby(data.lines).length} areas · ` +
    `${km2.toFixed(0)} km² · ${data.config.dataset.name}, min score ${data.config.search.min_score}`;
}
