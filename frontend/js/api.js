// Calls to the hlfind server (see src/server.hpp).

async function check(res) {
  if (res.ok) return res.json();
  let msg = `${res.status} ${res.statusText}`;
  try { msg = (await res.json()).error ?? msg; } catch { /* not JSON */ }
  throw new Error(msg);
}

export async function getSpots() {
  return check(await fetch('/api/spots'));
}

// Terrain and surface along a line (anything with x1, y1, x2, y2 in map coordinates).
export async function getProfile({ x1, y1, x2, y2 }) {
  return check(await fetch(`/api/profile?${new URLSearchParams({ x1, y1, x2, y2 })}`));
}

export async function getMarks() {
  return check(await fetch('/api/marks'));
}

export async function putMarks(marks) {
  return check(await fetch('/api/marks', {
    method: 'PUT',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(marks, null, 1),
  }));
}

// bounds: {south, west, north, east} in degrees; overrides: TOML text.
export async function search(bounds, overrides) {
  const q = new URLSearchParams(bounds);
  return check(await fetch(`/api/search?${q}`, { method: 'POST', body: overrides }));
}
