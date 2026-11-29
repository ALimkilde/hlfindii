// Holds the page state and connects data, marks, map and sidebar.

import * as api from './api.js';
import { colorFor, groupNearby } from './geo.js';
import { MapView, OVERLAY_COLOR } from './mapview.js';
import { drawProfile } from './profile.js';
import { Marks } from './marks.js';
import * as ui from './ui.js';

const state = {
  data: null,       // the database: {config, stats, lines}
  overlay: null,    // last area search result, same shape, or null
  marks: new Marks(),
  selected: null,   // {line, mark, overlay} or null
  cancelDraw: null, // set while drawing a rectangle
};

const map = new MapView('map', {
  selectLine: (line) => select(line),
  selectOrphan: (mark) => selectMark(mark),
  removeArea: async (area) => {
    await saving(() => state.marks.removeArea(area));
    render();
  },
});

function passes(line, f) {
  if (f.lenMin !== null && line.length < f.lenMin) return false;
  if (f.lenMax !== null && line.length > f.lenMax) return false;
  if (f.height !== null && line.height < f.height) return false;
  if (f.score !== null && line.score < f.score) return false;
  if (f.walk !== null && line.walkable_m < f.walk) return false;
  if (f.hmean !== null && line.hmean < f.hmean) return false;
  const mark = state.marks.find(line);
  if (!f.statuses.has(mark?.status ?? 'unchecked')) return false;
  if (f.rating !== null && mark?.rating && mark.rating < f.rating) return false;
  if (f.hideRejected && state.marks.inRejectedArea(line)) return false;
  return true;
}

function render() {
  if (!state.data) return;
  const f = ui.readFilters();
  const lines = state.data.lines.filter((l) => passes(l, f));
  const overlay = (state.overlay?.lines ?? []).filter((l) => passes(l, f));

  // Colour scale: over the visible database lines unless set by the user.
  const values = lines.map((l) => l[f.colorBy]).filter(Number.isFinite);
  const auto = { min: Math.min(...values), max: Math.max(...values) };
  const range = { min: f.colorMin ?? auto.min, max: f.colorMax ?? auto.max };
  const color = (l) => colorFor((l[f.colorBy] - range.min) / (range.max - range.min || 1));

  // Areas: nearby lines together, best line first, best areas first.
  const byMetric = (a, b) => (b[f.metric] ?? -Infinity) - (a[f.metric] ?? -Infinity);
  const groups = groupNearby([...overlay, ...lines]).map((g) => g.sort(byMetric));
  groups.sort((a, b) => byMetric(a[0], b[0]));
  const overlaySet = new Set(state.overlay?.lines ?? []);
  const isOverlay = (l) => overlaySet.has(l);
  const m = ui.METRICS[f.metric];

  const allLines = [...state.data.lines, ...(state.overlay?.lines ?? [])];
  map.render({
    lines,
    overlay,
    color,
    spots: groups.map((g) => ({
      lines: g,
      color: isOverlay(g[0]) ? OVERLAY_COLOR : color(g[0]),
      label: `${g.length} line${g.length > 1 ? 's' : ''} · best ${m.label.toLowerCase()} ${g[0][f.metric].toFixed(m.digits)} ${m.unit}`,
    })),
    orphans: state.marks.orphans(allLines),
    areas: state.marks.areas,
    selected: state.selected?.line ?? state.selected?.mark ?? null,
  });

  ui.renderList(groups, {
    metric: f.metric,
    color,
    isOverlay,
    selected: state.selected?.line,
    marks: state.marks,
    onSelect: (line) => { select(line); map.zoomTo(line); },
    onSelectArea: (group) => map.fitLines(group),
    total: allLines.length,
  });
  ui.renderLegend(f.colorBy, range, auto);
  ui.renderOverlayInfo(state.overlay, () => { state.overlay = null; render(); });
}

function select(line) {
  const overlay = state.overlay?.lines.includes(line) ?? false;
  state.selected = { line, mark: state.marks.find(line), overlay };
  showDetails();
  render();
}

function selectMark(mark) {
  state.selected = { line: null, mark, overlay: false };
  showDetails();
  render();
}

function showDetails() {
  ui.renderDetails(state.selected, {
    onSave: async (target, values) => {
      const mark = await saving(() => state.marks.set(target, values));
      if (!mark) return;
      state.selected.mark = mark;
      showDetails();
      ui.detailsMessage('Saved');
      render();
    },
    onRemove: async (mark) => {
      if (!(await saving(() => state.marks.remove(mark)))) return;
      if (state.selected.line) {
        state.selected.mark = null;
        showDetails();
      } else {
        closeDetails();
      }
      render();
    },
    onClose: closeDetails,
  });
  map.resize();
  showProfile();
}

// Profiles are fetched once per line (or mark) and kept.
const profiles = new WeakMap();

async function showProfile() {
  const { line, mark } = state.selected;
  const target = line ?? mark;
  const el = document.getElementById('d-profile');
  if (!profiles.has(target)) profiles.set(target, api.getProfile(target));
  try {
    const profile = await profiles.get(target);
    if (el.isConnected) drawProfile(el, profile, line, state.data.config.line_model);
  } catch (e) {
    profiles.delete(target);
    if (el.isConnected) el.innerHTML = `<span class="error">No profile: ${e.message}</span>`;
  }
}

function closeDetails() {
  state.selected = null;
  ui.hideDetails();
  map.resize();
  render();
}

// Runs a marks change; shows an error and returns undefined if saving failed.
async function saving(fn) {
  try {
    return (await fn()) ?? true;
  } catch (e) {
    alert(`Could not save marks: ${e.message}`);
    state.marks = await Marks.load();   // back to what the server has
    render();
    return undefined;
  }
}

// --- Tools: draw a rectangle, then reject it or search it ---------------------

function startDrawing(button, hint, onRectangle) {
  if (state.cancelDraw) state.cancelDraw();
  button.classList.add('active');
  ui.setToolHint(hint + ' (Esc to cancel)');
  state.cancelDraw = map.drawRectangle((bounds) => {
    state.cancelDraw = null;
    button.classList.remove('active');
    ui.setToolHint('');
    if (bounds) onRectangle(bounds);
  });
}

document.getElementById('btn-reject').onclick = (e) =>
  startDrawing(e.target, 'Drag a rectangle over the area to reject', async (bounds) => {
    const note = prompt('Why is this area not good? (optional)', '') ?? null;
    if (note === null) return;   // cancelled
    await saving(() => state.marks.addArea(bounds, note));
    render();
  });

document.getElementById('btn-search').onclick = (e) =>
  startDrawing(e.target, 'Drag a rectangle over the area to search', (bounds) => {
    ui.renderSearchPanel(bounds, state.data.config, {
      onRun: async (overrides) => {
        ui.searchMessage('Searching…');
        try {
          state.overlay = await api.search(bounds, overrides);
          ui.hideSearchPanel();
          render();
          map.fitLines(state.overlay.lines);
        } catch (err) {
          ui.searchMessage(err.message, true);
        }
      },
      onCancel: () => ui.hideSearchPanel(),
    });
  });

// --- Start ----------------------------------------------------------------------

async function start() {
  ui.initFilters(render);
  try {
    [state.data, state.marks] = await Promise.all([api.getSpots(), Marks.load()]);
  } catch (e) {
    document.getElementById('run-info').innerHTML = `<span class="error">Could not load data: ${e.message}</span>`;
    return;
  }
  ui.renderRunInfo(state.data);
  render();
  map.fitLines(state.data.lines);
}

start();
