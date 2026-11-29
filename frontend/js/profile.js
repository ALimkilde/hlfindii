// Profile plot of a line: terrain and surface from the 2 m data, with the line
// model on top (see src/hl_model.hpp): the sagging line and the depths a
// walker, a leash fall and a backup fall reach.

const COLORS = {
  terrain: '#8b6b4a',
  surface: '#4f7a3a',
  line: '#111',
  walk: '#555',
  leash: '#e07b00',
  backup: '#d0182f',
};

const SVG = 'http://www.w3.org/2000/svg';

// The depths of src/hl_model.hpp for a line of length L.
function lineModel(model, L) {
  let b = 0;
  while (b + 1 < model.band_from_m.length && L >= model.band_from_m[b + 1]) b++;
  const shape = (d, k) => {
    const g = (4 * d * (L - d)) / (L * L);
    return (g * (1 + k)) / (1 + k * g);
  };
  const sag = (d) => model.sag_ratio[b] * L * shape(d, model.walk_shape);
  const leash = (d) => sag(d) + model.leash_clearance_m;
  const backup = (d) => leash(d) + (model.backup_b0_m[b] + model.backup_b1[b] * L) * shape(d, model.backup_shape);
  return { sag, leash, backup };
}

// profile: {d, terrain, surface} from /api/profile; line: the Line (null for a
// mark without one: then only the ground is drawn); model: config.line_model.
export function drawProfile(el, profile, line, model) {
  const W = el.clientWidth || 370, H = 230;
  const m = { left: 38, right: 8, top: 8, bottom: 24 };
  const L = profile.d.at(-1) ?? 0;

  // Heights relative to the lower anchor (h_ref = 0, as in LineModel); absolute
  // heights when there is no line.
  const ref = line ? Math.min(line.anchor1, line.anchor2) : 0;
  const rel = (hs) => hs.map((h) => (Number.isFinite(h) ? h - ref : null));
  const terrain = rel(profile.terrain), surface = rel(profile.surface);
  const anchors = line ? [[0, line.anchor1 - ref], [L, line.anchor2 - ref]] : [];

  // Model curves: depths below the lower anchor.
  const curves = {};
  if (line) {
    const depth = lineModel(model, L);
    curves.line = profile.d.map((d) => -depth.sag(d));
    curves.walk = profile.d.map((d) => -depth.sag(d) - model.walk_clearance_m);
    curves.leash = profile.d.map((d) => -depth.leash(d));
    curves.backup = profile.d.map((d) => -depth.backup(d));
  }

  const all = [...terrain, ...surface, ...Object.values(curves).flat(), ...anchors.map((a) => a[1])].filter(Number.isFinite);
  if (!all.length) {
    el.textContent = 'No height data along this line.';
    return;
  }
  const [yMin, yMax] = [Math.min(...all), Math.max(...all)];
  const pad = (yMax - yMin) * 0.05 || 1;
  const x = (d) => m.left + (d / (L || 1)) * (W - m.left - m.right);
  const y = (h) => H - m.bottom - ((h - (yMin - pad)) / (yMax - yMin + 2 * pad)) * (H - m.top - m.bottom);

  const svg = node('svg', { width: W, height: H, viewBox: `0 0 ${W} ${H}` });

  // Axes and grid.
  for (const h of ticks(yMin, yMax, 5)) {
    svg.append(node('line', { x1: m.left, x2: W - m.right, y1: y(h), y2: y(h), stroke: h === 0 && line ? '#999' : '#e5e5e5' }));
    svg.append(text(m.left - 4, y(h) + 4, h, 'end'));
  }
  for (const d of ticks(0, L, 6)) svg.append(text(x(d), H - m.bottom + 14, d, 'middle'));

  // Obstacles are ignored this close to the anchors.
  if (line) {
    for (const [a, b] of [[0, model.obstacle_free_m], [L - model.obstacle_free_m, L]])
      svg.append(node('rect', { x: x(a), y: m.top, width: x(b) - x(a), height: H - m.top - m.bottom, fill: '#f3f3f3' }));
  }

  // Ground: terrain filled, surface (trees, buildings) as a line.
  const base = y(yMin - pad);
  svg.append(node('path', { d: area(profile.d, terrain, x, y, base), fill: '#e4d6c3', stroke: 'none' }));
  svg.append(node('path', { d: path(profile.d, surface, x, y), fill: 'none', stroke: COLORS.surface, 'stroke-width': 1 }));
  svg.append(node('path', { d: path(profile.d, terrain, x, y), fill: 'none', stroke: COLORS.terrain, 'stroke-width': 1.5 }));

  if (line) {
    svg.append(curve(profile.d, curves.backup, x, y, COLORS.backup, '5 3'));
    svg.append(curve(profile.d, curves.leash, x, y, COLORS.leash, '5 3'));
    svg.append(curve(profile.d, curves.walk, x, y, COLORS.walk, '2 2'));
    svg.append(curve(profile.d, curves.line, x, y, COLORS.line, null, 2));
    for (const [d, h] of anchors)
      svg.append(node('circle', { cx: x(d), cy: y(h), r: 4, fill: '#fff', stroke: '#000', 'stroke-width': 2 }));
  }

  const legend = document.createElement('div');
  legend.className = 'profile-legend';
  const items = [['terrain', 'Terrain'], ['surface', 'Surface']];
  if (line) items.push(['line', 'Line'], ['walk', 'Walk'], ['leash', 'Leash fall'], ['backup', 'Backup fall']);
  legend.innerHTML = items.map(([k, label]) => `<span><i style="background:${COLORS[k]}"></i>${label}</span>`).join('');

  const caption = document.createElement('div');
  caption.textContent = line
    ? `Height [m] relative to the lower anchor (${ref.toFixed(1)} m a.s.l.); grey: obstacles ignored`
    : 'Height [m a.s.l.] against distance from end 1 [m]';
  el.replaceChildren(caption, svg, legend);
}

function node(name, attrs) {
  const n = document.createElementNS(SVG, name);
  for (const [k, v] of Object.entries(attrs)) n.setAttribute(k, v);
  return n;
}

function text(x, y, s, anchor) {
  const t = node('text', { x, y, 'text-anchor': anchor, 'font-size': 11, fill: '#555' });
  t.textContent = typeof s === 'number' ? Math.round(s) : s;
  return t;
}

function curve(ds, hs, x, y, color, dash, width = 1.5) {
  const attrs = { d: path(ds, hs, x, y), fill: 'none', stroke: color, 'stroke-width': width };
  if (dash) attrs['stroke-dasharray'] = dash;
  return node('path', attrs);
}

// SVG path through the points; breaks at missing values (null = no data).
function path(ds, hs, x, y) {
  let s = '', pen = false;
  ds.forEach((d, i) => {
    if (!Number.isFinite(hs[i])) return void (pen = false);
    s += `${pen ? 'L' : 'M'}${x(d).toFixed(1)},${y(hs[i]).toFixed(1)}`;
    pen = true;
  });
  return s;
}

// Filled area between the values and the bottom of the plot, one piece per run of data.
function area(ds, hs, x, y, base) {
  let s = '', run = [];
  const flush = () => {
    if (run.length) s += `M${x(run[0][0])},${base}` + run.map(([d, h]) => `L${x(d).toFixed(1)},${y(h).toFixed(1)}`).join('') + `L${x(run.at(-1)[0])},${base}Z`;
    run = [];
  };
  ds.forEach((d, i) => (Number.isFinite(hs[i]) ? run.push([d, hs[i]]) : flush()));
  flush();
  return s;
}

// About n round tick values between lo and hi.
function ticks(lo, hi, n) {
  const raw = (hi - lo) / n || 1;
  const mag = 10 ** Math.floor(Math.log10(raw));
  const step = [1, 2, 5, 10].map((f) => f * mag).find((s) => s >= raw);
  const out = [];
  for (let v = Math.ceil(lo / step) * step; v <= hi + 1e-9; v += step) out.push(v);
  return out;
}
