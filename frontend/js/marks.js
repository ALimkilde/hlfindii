// Your marks, stored by the server in a marks file (default db/marks.json, shared by all dbs):
//   { version: 1,
//     spots: [{x1, y1, x2, y2, lat1, lon1, lat2, lon2, status, rating, note, updated}],
//     areas: [{south, west, north, east, rating: 0, note, created}] }
// A spot mark keeps its own anchor coordinates and applies to every line
// within MATCH_RADIUS_M at both ends, so marks survive new search runs.

import * as api from './api.js';
import { inRect, lineDistance, MATCH_RADIUS_M } from './geo.js';

export const STATUSES = [
  ['unchecked', 'Not checked'],
  ['interesting', 'Interesting'],
  ['visited', 'Visited'],
  ['not_spot', 'Not a real spot'],
];

export class Marks {
  constructor(data = {}) {
    this.spots = data.spots ?? [];
    this.areas = data.areas ?? [];
  }

  static async load() {
    return new Marks(await api.getMarks());
  }

  save() {
    return api.putMarks({ version: 1, spots: this.spots, areas: this.areas });
  }

  // The mark that applies to a line, or null.
  find(line) {
    return this.spots.find((m) => lineDistance(m, line) <= MATCH_RADIUS_M) ?? null;
  }

  status(line) {
    return this.find(line)?.status ?? 'unchecked';
  }

  // Create or update the mark for a line.
  async set(line, { status, rating, note }) {
    let m = this.find(line);
    if (!m) {
      const { x1, y1, x2, y2, lat1, lon1, lat2, lon2 } = line;
      m = { x1, y1, x2, y2, lat1, lon1, lat2, lon2 };
      this.spots.push(m);
    }
    Object.assign(m, { status, rating, note, updated: new Date().toISOString() });
    await this.save();
    return m;
  }

  async remove(mark) {
    this.spots = this.spots.filter((m) => m !== mark);
    await this.save();
  }

  // Marks that match none of the given lines (their spot is not in the data).
  orphans(lines) {
    return this.spots.filter((m) => !lines.some((l) => lineDistance(m, l) <= MATCH_RADIUS_M));
  }

  inRejectedArea(line) {
    return this.areas.some((a) => a.rating === 0 && inRect(line.mid_lat, line.mid_lon, a));
  }

  async addArea(bounds, note) {
    this.areas.push({ ...bounds, rating: 0, note, created: new Date().toISOString() });
    await this.save();
  }

  async removeArea(area) {
    this.areas = this.areas.filter((a) => a !== area);
    await this.save();
  }
}
