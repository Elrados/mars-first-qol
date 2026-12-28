// Polywerk build script for the new parts: three lamps and the speedometer.
// Part space: the mount faces +Z (ring at z = 0.5), the front looks towards -Z.
// Every part consists of <name>_base (mount and yoke) and <name>_head (tilts around the X axis at z = pivot).
export default function (scene, lib) {
  const M = { body: '#eceaf0', accent: '#ffd25a', dark: '#64607a', lens: '#b9d4e8' };
  lib.apply(Object.entries(M).map(([name, color]) => ({ op: 'material', name, color })));
  const op = (o) => lib.apply([o]);
  let n = 0;
  const parts = [];
  const add = (o) => { const name = `p${n++}`; op({ op: 'primitive', name, ...o }); parts.push(name); return name; };
  const join = (name) => {
    const all = parts.splice(0);
    lib.apply([{ op: 'use', object: all[0] }, { op: 'applyTransform' }, { op: 'join', objects: all, into: all[0] }, { op: 'object', name: all[0], rename: name }]);
  };
  // Solid of revolution around the Z axis; profile = [radius, z] from low to high z.
  const turn = (profile, material, z = 0, segments = 32) => add({ type: 'lathe', profile, segments, caps: true, material, rotation: [90, 0, 0], at: [0, 0, z] });
  // Ring with a rectangular section, open in the middle.
  const ring = (r1, r2, z1, z2, material, z = 0) => add({ type: 'lathe', profile: [[r1, z1], [r2, z1], [r2, z2], [r1, z2]], segments: 32, close: true, material, rotation: [90, 0, 0], at: [0, 0, z] });
  const box = (size, at, material, bevel = 0) => {
    const name = add({ type: 'cube', size, at, material });
    if (bevel) lib.apply([{ op: 'use', object: name }, { op: 'bevel', select: { mode: 'edges', sharp: 30 }, width: bevel, segments: 1, profile: 0 }]);
    return name;
  };
  const bolt = (x, z, r, w, material = 'dark') => add({ type: 'cylinder', radius: r, height: w, segments: 16, material, rotation: [0, 0, 90], at: [x, 0, z] });
  // Yoke arm: a plate in the YZ plane, round at the pivot end.
  const arm = (x, zTop, pivot, half, thick, material = 'body') => {
    const pts = [[zTop, -half], [zTop, half]];
    for (let i = 0; i <= 10; i++) { const a = Math.PI / 2 + (i / 10) * Math.PI; pts.push([pivot + Math.cos(a) * half, Math.sin(a) * half]); }
    add({ type: 'shape', points: pts.reverse(), depth: thick, material, rotation: [0, -90, 0], at: [x, 0, 0] });
  };
  // The socket all original parts share: a ring with a recess.
  const mount = (z, r2 = 0.3) => turn([[r2, z], [0.4, z + 0.05], [0.4, 0.5], [0.24, 0.5], [0.24, 0.42]], 'body');

  // 1. small headlight
  mount(0.36);
  box([0.78, 0.3, 0.07], [0, 0, 0.35], 'body', 0.02);
  for (const s of [-1, 1]) { arm(s * 0.36, 0.36, -0.07, 0.13, 0.06); bolt(s * 0.405, -0.07, 0.075, 0.05); }
  join('small_base');
  turn([[0.12, 0.25], [0.12, 0.29]], 'dark', -0.07);
  turn([[0.27, -0.24], [0.27, 0.02], [0.24, 0.12], [0.18, 0.2], [0.1, 0.25]], 'body', -0.07);
  ring(0.25, 0.315, -0.33, -0.21, 'dark', -0.07);
  turn([[0.12, -0.31], [0.21, -0.29], [0.26, -0.26], [0.26, -0.24]], 'lens', -0.07);
  for (const s of [-1, 1]) bolt(s * 0.3, -0.07, 0.06, 0.08);
  join('small_head');

  // 2. large headlight
  mount(0.3, 0.26);
  turn([[0.26, 0.2], [0.26, 0.31]], 'dark');
  box([1.5, 0.46, 0.1], [0, 0, 0.18], 'body', 0.03);
  for (const s of [-1, 1]) { arm(s * 0.7, 0.2, -0.6, 0.2, 0.1); bolt(s * 0.78, -0.6, 0.13, 0.08, 'accent'); }
  join('large_base');
  turn([[0.2, 0.54], [0.2, 0.62]], 'dark', -0.6);
  turn([[0.54, -0.42], [0.54, 0.0], [0.5, 0.18], [0.42, 0.34], [0.32, 0.46], [0.18, 0.54]], 'body', -0.6);
  turn([[0.555, -0.28], [0.555, -0.16]], 'accent', -0.6);
  ring(0.5, 0.61, -0.56, -0.38, 'dark', -0.6);
  turn([[0.25, -0.5], [0.42, -0.47], [0.51, -0.43], [0.51, -0.41]], 'lens', -0.6);
  for (const x of [-0.2, 0.2]) box([0.05, 0.98, 0.05], [x, 0, -0.6 - 0.53], 'dark');
  box([1.04, 0.05, 0.05], [0, 0, -0.6 - 0.53], 'dark');
  for (const s of [-1, 1]) bolt(s * 0.6, -0.6, 0.1, 0.14);
  join('large_head');

  // 3. floodlight
  mount(0.3, 0.3);
  box([2.3, 0.4, 0.1], [0, 0, 0.27], 'body', 0.03);
  for (const s of [-1, 1]) { arm(s * 1.1, 0.3, -0.42, 0.16, 0.1); bolt(s * 1.18, -0.42, 0.11, 0.08, 'accent'); }
  join('flood_base');
  box([1.94, 1.0, 0.3], [0, 0, -0.42 - 0.02], 'body', 0.06);
  for (let i = 0; i < 7; i++) box([0.06, 0.8, 0.12], [-0.78 + i * 0.26, 0, -0.42 + 0.18], 'dark');
  for (const y of [-0.46, 0.46]) box([1.94, 0.08, 0.12], [0, y, -0.42 - 0.21], 'dark');
  for (const x of [-0.93, 0.93]) box([0.08, 0.84, 0.12], [x, 0, -0.42 - 0.21], 'dark');
  box([1.78, 0.05, 0.08], [0, 0, -0.42 - 0.2], 'dark');
  for (let i = 1; i < 4; i++) box([0.05, 0.84, 0.08], [-0.89 + i * 0.445, 0, -0.42 - 0.2], 'dark');
  for (let i = 0; i < 4; i++) for (const y of [-0.22, 0.22]) box([0.36, 0.34, 0.05], [-0.6675 + i * 0.445, y, -0.42 - 0.19], 'lens', 0.02);
  for (const s of [-1, 1]) bolt(s * 1.01, -0.42, 0.09, 0.1);
  join('flood_head');

  // 4. speedometer; the needle points up and is turned by the mod (see src/speedometer.cpp for the dial layout)
  const P = -0.76;
  mount(0.3, 0.26);
  box([2.26, 0.44, 0.1], [0, 0, 0.27], 'body', 0.03);
  for (const s of [-1, 1]) { arm(s * 1.08, 0.3, P, 0.17, 0.1); bolt(s * 1.16, P, 0.12, 0.08, 'accent'); }
  join('speedo_base');
  turn([[0.22, 0.28], [0.22, 0.35]], 'dark', P);
  turn([[0.88, -0.1], [0.88, 0.06], [0.8, 0.18], [0.62, 0.25], [0.22, 0.28]], 'body', P, 48);
  turn([[0.9, -0.04], [0.9, 0.04]], 'accent', P, 48);
  add({ type: 'lathe', profile: [[0.82, -0.2], [0.92, -0.2], [0.96, -0.16], [0.96, -0.07], [0.82, -0.07]], segments: 48, close: true, material: 'body', rotation: [90, 0, 0], at: [0, 0, P] });
  turn([[0.83, -0.12], [0.83, -0.08]], 'dark', P, 48);
  for (let i = 0; i <= 10; i++) {
    const a = (-120 + i * 24) * Math.PI / 180, long = i % 5 === 0, r = long ? 0.655 : 0.685;
    add({ type: 'cube', size: [long ? 0.09 : 0.06, long ? 0.2 : 0.14, 0.03], material: 'lens', at: [Math.sin(a) * r, Math.cos(a) * r, P - 0.13], rotation: [0, 0, -a * 180 / Math.PI] });
  }
  for (const s of [-1, 1]) bolt(s * 0.96, P, 0.1, 0.16);
  join('speedo_head');
  add({ type: 'shape', points: [[-0.06, -0.15], [0.06, -0.15], [0.02, 0.62], [-0.02, 0.62]], depth: 0.03, material: 'accent', at: [0, 0, P - 0.165] });
  turn([[0.11, -0.2], [0.11, -0.12]], 'body', P, 24);
  join('speedo_needle');
}
