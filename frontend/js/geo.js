// Small geometry helpers.

// Marks attach to lines within this distance at both ends (same rule as clustering).
export const MATCH_RADIUS_M = 50;

// Max distance between corresponding ends, for the better of the two anchor
// orders; uses map coordinates (x1, y1, x2, y2 in metres). Same as cluster.cpp.
export function lineDistance(a, b) {
  const d = (x1, y1, x2, y2) => Math.hypot(x1 - x2, y1 - y2);
  const same = Math.max(d(a.x1, a.y1, b.x1, b.y1), d(a.x2, a.y2, b.x2, b.y2));
  const swapped = Math.max(d(a.x1, a.y1, b.x2, b.y2), d(a.x2, a.y2, b.x1, b.y1));
  return Math.min(same, swapped);
}

// r: {south, west, north, east}
export function inRect(lat, lon, r) {
  return lat >= r.south && lat <= r.north && lon >= r.west && lon <= r.east;
}

// Approximate area of a lat/lon rectangle in km².
export function areaKm2(r) {
  const kmPerDeg = 111.32;
  const lat = (r.south + r.north) / 2 * Math.PI / 180;
  return (r.north - r.south) * kmPerDeg * (r.east - r.west) * kmPerDeg * Math.cos(lat);
}

// Lines whose midpoints are within this distance (chained) form one area in the list.
export const AREA_RADIUS_M = 200;

// Groups lines into areas: single linkage on midpoints, via a grid of
// radius-sized cells so only neighbouring cells are compared.
export function groupNearby(lines, radius = AREA_RADIUS_M) {
  const mid = lines.map((l) => [(l.x1 + l.x2) / 2, (l.y1 + l.y2) / 2]);
  const parent = lines.map((_, i) => i);
  const root = (i) => {
    while (parent[i] !== i) i = parent[i] = parent[parent[i]];
    return i;
  };
  const cell = (v) => Math.floor(v / radius);
  const grid = new Map();
  mid.forEach(([x, y], i) => {
    const key = `${cell(x)},${cell(y)}`;
    if (!grid.has(key)) grid.set(key, []);
    grid.get(key).push(i);
  });
  mid.forEach(([x, y], i) => {
    for (let dx = -1; dx <= 1; ++dx)
      for (let dy = -1; dy <= 1; ++dy)
        for (const j of grid.get(`${cell(x) + dx},${cell(y) + dy}`) ?? [])
          if (j > i && Math.hypot(x - mid[j][0], y - mid[j][1]) <= radius) parent[root(i)] = root(j);
  });
  const groups = new Map();
  lines.forEach((l, i) => {
    const r = root(i);
    if (!groups.has(r)) groups.set(r, []);
    groups.get(r).push(l);
  });
  return [...groups.values()];
}

// Colour for t in [0, 1]: dark blue (low) via purple and pink to orange (high).
// No green or yellow, which disappear against the map.
const PALETTE = [[13, 8, 135], [106, 0, 168], [177, 42, 144], [225, 100, 98], [252, 166, 54]];

export function colorFor(t) {
  const c = Math.min(1, Math.max(0, Number.isFinite(t) ? t : 0)) * (PALETTE.length - 1);
  const i = Math.min(Math.floor(c), PALETTE.length - 2), f = c - i;
  const [r, g, b] = PALETTE[i].map((v, k) => Math.round(v + f * (PALETTE[i + 1][k] - v)));
  return `rgb(${r}, ${g}, ${b})`;
}
