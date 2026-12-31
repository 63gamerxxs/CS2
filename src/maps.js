// Four original layouts, described as rectangles carved out of solid rock. Pure data.
export const CELL = 2, SIZE = 32, WALL_H = 5, ROOF_H = 3.4;

export function rng(seed) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function build(def) {
  const g = Array.from({ length: SIZE }, () => Array(SIZE).fill('#'));
  const fill = (ch, [x, z, w = 1, h = 1]) => {
    for (let j = z; j < z + h; j++) for (let i = x; i < x + w; i++) g[j][i] = ch;
  };
  def.open.forEach((r) => fill('.', r));
  def.roof.forEach((r) => fill('r', r));
  def.A.forEach((r) => fill('A', r));
  def.B.forEach((r) => fill('B', r));
  for (const [ch, cells] of Object.entries(def.props)) cells.forEach((c) => fill(ch, c));
  return { ...def, grid: g };
}

// Legend for props: c crate, C stacked crates, k container, b barrels, s sandbags, L lamp post, m market stall, F fountain
const COMMON_OPEN = [
  [11, 26, 10, 5],  // T spawn
  [12, 2, 8, 5],    // CT spawn
  [2, 2, 8, 8],     // B site
  [22, 2, 8, 8],    // A site
  [9, 3, 3, 3],     // CT -> B
  [20, 3, 3, 3],    // CT -> A
];

export const MAPS = {
  saffron: build({
    name: 'Saffron Court', blurb: 'Old-town souk in the afternoon sun', seed: 5,
    theme: { sky: [0x3d7ec9, 0xf0dfc0], fog: 0xe2cfa8, sun: [1.3, 1.05, .72], sunDir: [-.42, .72, .55], amb: [.34, .4, .56], lamp: [1.7, 1.0, .45],
      ground: '#b79c70', floor: '#a48f72', wall: '#d4b78a', brick: '#b9744c', base: '#9a8466', metal: '#3e7c78', wood: '#9c6a36', trim: '#a4502f', tree: 'palm' },
    open: [...COMMON_OPEN,
      [2, 24, 9, 5], [21, 25, 9, 4],
      [2, 17, 3, 8], [2, 15, 10, 3], [5, 10, 4, 6],       // west lanes
      [27, 19, 3, 7], [20, 19, 10, 3], [20, 9, 3, 11], [23, 9, 4, 3], // east dogleg
      [11, 13, 8, 8], [14, 21, 3, 6],                      // the court
      [14, 7, 3, 6], [8, 9, 6, 3], [18, 15, 3, 3],
    ],
    roof: [[5, 11, 4, 4], [20, 13, 3, 4], [14, 8, 3, 4], [9, 3, 3, 3]],
    A: [[23, 3, 5, 5]], B: [[3, 3, 5, 5]],
    props: {
      F: [[14, 16, 2, 2]],
      m: [[11, 13], [18, 20], [2, 26], [29, 27], [22, 2], [9, 2]],
      c: [[24, 6], [6, 4], [12, 19], [21, 21], [3, 19], [28, 22]],
      C: [[26, 4], [4, 6], [11, 17], [25, 10]],
      b: [[29, 2], [2, 2], [18, 13], [8, 15], [21, 9]],
      s: [[25, 8], [5, 8], [15, 9]],
      L: [[29, 9], [2, 9], [13, 27], [19, 2], [11, 20], [18, 16]],
    },
  }),
  sandgate: build({
    name: 'Sandgate', blurb: 'Sun-baked market town', seed: 7,
    theme: { sky: [0x3f7fc4, 0xd9e6ee], fog: 0xd8cfb8, sun: [1.35, 1.18, .9], sunDir: [.45, .8, .3], amb: [.38, .42, .52], lamp: [1.5, .9, .4],
      ground: '#c2a672', floor: '#a99a80', wall: '#d2b98c', brick: '#b07552', base: '#8d8270', metal: '#6f7f7a', wood: '#a9793f', trim: '#8a5a38', tree: 'palm' },
    open: [...COMMON_OPEN,
      [2, 25, 9, 4], [2, 10, 4, 16],          // B long
      [21, 25, 9, 4], [26, 10, 4, 16],        // A long
      [14, 9, 4, 17], [14, 7, 4, 3],          // mid
      [6, 17, 8, 3], [18, 13, 8, 3],          // connectors
      [9, 11, 5, 3], [8, 9, 3, 3],            // mid -> B
    ],
    roof: [[2, 15, 4, 4], [18, 13, 5, 3], [9, 3, 3, 3]],
    A: [[23, 3, 5, 5]], B: [[4, 3, 5, 5]],
    props: {
      c: [[24, 5], [25, 5], [27, 7], [5, 5], [7, 3], [15, 17], [28, 18], [3, 22], [12, 28], [19, 27]],
      C: [[25, 4], [4, 6], [16, 13], [22, 8, 2, 1], [8, 7]],
      b: [[29, 2], [2, 2], [17, 22], [6, 25], [21, 5]],
      s: [[23, 8], [28, 4], [6, 8], [14, 11], [12, 6]],
      L: [[29, 9], [2, 9], [14, 25], [19, 2]],
    },
  }),
  depot: build({
    name: 'Depot 9', blurb: 'Freight yard at dusk', seed: 23,
    theme: { sky: [0x1c2448, 0xd9785a], fog: 0x6b5566, sun: [1.0, .6, .42], sunDir: [-.65, .5, .35], amb: [.34, .36, .55], lamp: [2.2, 1.6, .85],
      ground: '#5c5b58', floor: '#77787a', wall: '#8a8f94', brick: '#86503f', base: '#4d5054', metal: '#3f6276', wood: '#8d6b45', trim: '#c49a2c', tree: 'pine' },
    open: [...COMMON_OPEN,
      [2, 22, 9, 7], [2, 10, 6, 13],
      [21, 22, 9, 7], [24, 10, 6, 13],
      [13, 18, 6, 9], [11, 11, 10, 8], [14, 7, 4, 4],
      [8, 13, 3, 3], [21, 13, 3, 3],
      [8, 24, 5, 2], [19, 24, 3, 2],
    ],
    roof: [[11, 11, 10, 8], [2, 14, 6, 5], [9, 3, 3, 3]],
    A: [[23, 3, 5, 5]], B: [[3, 3, 5, 5]],
    props: {
      k: [[24, 6, 3, 1], [5, 3, 1, 3], [3, 25, 3, 1], [26, 24, 1, 3], [27, 14, 1, 3]],
      c: [[23, 4], [7, 7], [13, 13], [18, 16], [16, 21], [5, 12]],
      C: [[15, 14, 2, 2], [28, 8], [2, 7], [12, 17], [19, 12]],
      b: [[29, 2], [2, 2], [13, 26], [29, 28], [7, 18], [20, 18]],
      s: [[25, 8], [4, 8], [15, 23], [15, 5]],
      L: [[13, 2], [18, 2], [22, 9], [9, 9], [13, 20], [18, 20], [13, 12], [18, 17], [4, 20], [27, 20], [3, 15], [6, 17]],
    },
  }),
  frostline: build({
    name: 'Frostline', blurb: 'Snowbound research post', seed: 41,
    theme: { sky: [0x7d99b8, 0xe6edf3], fog: 0xccd8e4, sun: [1.0, 1.02, 1.08], sunDir: [.3, .65, -.55], amb: [.48, .54, .66], lamp: [1.8, 1.2, .6],
      ground: '#e3e8ee', floor: '#8b939c', wall: '#c6ccd1', brick: '#6e5a50', base: '#5f6a74', metal: '#a2462f', wood: '#7a5c40', trim: '#33465a', tree: 'pine' },
    open: [...COMMON_OPEN,
      [2, 24, 9, 5], [2, 10, 3, 14], [4, 16, 6, 3],
      [21, 24, 9, 5], [27, 10, 3, 14], [22, 16, 6, 3],
      [9, 14, 14, 6], [14, 19, 4, 7], [15, 7, 3, 7],
      [9, 7, 3, 8], [20, 7, 3, 8],
    ],
    roof: [[9, 7, 3, 7], [20, 7, 3, 7], [14, 21, 4, 4]],
    A: [[23, 3, 5, 5]], B: [[4, 3, 5, 5]],
    props: {
      k: [[15, 16, 2, 2]],
      c: [[24, 7], [7, 4], [10, 18], [21, 15], [28, 20], [3, 13]],
      C: [[26, 4, 1, 2], [5, 4, 1, 2], [12, 14], [19, 19], [16, 10]],
      b: [[2, 2], [29, 2], [9, 19], [22, 14], [12, 2]],
      s: [[25, 7], [6, 7], [15, 25], [16, 4], [13, 17], [18, 16]],
      L: [[9, 26], [22, 26], [13, 15], [19, 15], [2, 9], [29, 9]],
    },
  }),
};

export const SPAWNS = {
  T: [[15, 29], [13, 28], [17, 28], [14, 30], [18, 30]],
  CT: [[15, 3], [13, 4], [17, 4], [14, 2], [18, 2]],
};
