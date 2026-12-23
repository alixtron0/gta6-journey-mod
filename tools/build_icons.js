const fs = require('fs');
const path = require('path');
const { savePng, renderIcon, sdCircle, sdBox, sdSeg, sdDiamond, sdStar4, sdPoly } = require('./icon_canvas');

const U = (...ds) => Math.min(...ds);
const SUB = (a, b) => Math.max(a, -b);

// 11 custom icons mapped onto hud_textures.ztd slots for journeymod_icons.ztd
const ICONS = [
  // Side Missions: 4-point compass star + broken orbital ring
  {
    name: 'player_status_special_ability', size: 64, label: 'Side Missions (JM Compass)',
    sdf: (x, y) => {
      const star = sdStar4(x, y, 0, 0, 0.72, 0.22);
      const ring = Math.abs(sdCircle(x, y, 0, 0, 0.58)) - 0.065;
      const gap = Math.min(Math.abs(x), Math.abs(y)) - 0.16;
      const brokenRing = Math.max(ring, -gap);
      const core = sdCircle(x, y, 0, 0, 0.10);
      return SUB(U(star, brokenRing), core);
    }
  },
  // Active Mission / Guided Journey target: bold starburst + inner diamond
  {
    name: 'player_status_lungs', size: 64, label: 'Active Journey Target',
    sdf: (x, y) => {
      const star = sdStar4(x, y, 0, 0, 0.80, 0.26);
      const diag = sdStar4((x + y) * 0.7071, (y - x) * 0.7071, 0, 0, 0.52, 0.17);
      const outer = Math.abs(sdCircle(x, y, 0, 0, 0.68)) - 0.055;
      const cut = sdDiamond(x, y, 0, 0, 0.20, 0.20);
      return SUB(U(star, diag, outer), cut);
    }
  },
  // Upcoming Guided Journey Step: hollow diamond with double route chevrons
  {
    name: 'player_status_stamina', size: 64, label: 'Journey Route Step',
    sdf: (x, y) => {
      const frame = Math.abs(sdDiamond(x, y, 0, 0, 0.74, 0.74)) - 0.085;
      const c1 = U(sdSeg(x, y, -0.26, 0.02, 0, -0.26, 0.075), sdSeg(x, y, 0, -0.26, 0.26, 0.02, 0.075));
      const c2 = U(sdSeg(x, y, -0.22, 0.28, 0, 0.04, 0.065), sdSeg(x, y, 0, 0.04, 0.22, 0.28, 0.065));
      return U(frame, c1, c2);
    }
  },
  // Safes & Vaults: heavy vault door with 4-spoke dial wheel
  {
    name: 'player_status_health', size: 64, label: 'Safes & Vaults',
    sdf: (x, y) => {
      const body = sdBox(x, y, 0, 0.02, 0.64, 0.64, 0.14);
      const inner = sdBox(x, y, 0, 0.02, 0.44, 0.44, 0.06);
      const wheel = Math.abs(sdCircle(x, y, 0, 0.02, 0.24)) - 0.06;
      const spokes = U(
        sdSeg(x, y, -0.22, 0.02, 0.22, 0.02, 0.05),
        sdSeg(x, y, 0, -0.20, 0, 0.24, 0.05)
      );
      const hub = sdCircle(x, y, 0, 0.02, 0.09);
      const hinge1 = sdBox(x, y, -0.66, -0.26, 0.08, 0.10, 0.02);
      const hinge2 = sdBox(x, y, -0.66, 0.30, 0.08, 0.10, 0.02);
      return U(SUB(body, inner), wheel, spokes, hub, hinge1, hinge2);
    }
  },
  // Loot Spots: banded treasure chest with lid & lock clasp
  {
    name: 'player_status_cash_bag', size: 64, label: 'Loot Spots (Chest)',
    sdf: (x, y) => {
      const lid = sdBox(x, y, 0, -0.30, 0.66, 0.24, 0.14);
      const base = sdBox(x, y, 0, 0.26, 0.62, 0.32, 0.08);
      const seam = sdBox(x, y, 0, -0.04, 0.72, 0.055, 0);
      const clasp = sdBox(x, y, 0, -0.02, 0.14, 0.17, 0.04);
      const keyhole = sdCircle(x, y, 0, -0.02, 0.05);
      return SUB(U(SUB(U(lid, base), seam), clasp), keyhole);
    }
  },
  // Hidden Stashes: faceted diamond gem with top glint
  {
    name: 'player_status_jewelry_bag', size: 64, label: 'Hidden Stashes (Gem)',
    sdf: (x, y) => {
      const gem = sdPoly(x, y, [[-0.44, -0.46], [0.44, -0.46], [0.74, -0.08], [0, 0.68], [-0.74, -0.08]]);
      const cutH = sdBox(x, y, 0, -0.08, 0.76, 0.045, 0);
      const cutL = sdSeg(x, y, -0.26, -0.48, -0.22, -0.08, 0.035);
      const cutR = sdSeg(x, y, 0.26, -0.48, 0.22, -0.08, 0.035);
      const cutBL = sdSeg(x, y, -0.22, -0.08, 0, 0.64, 0.035);
      const cutBR = sdSeg(x, y, 0.22, -0.08, 0, 0.64, 0.035);
      return SUB(gem, U(cutH, cutL, cutR, cutBL, cutBR));
    }
  },
  // Hidden Cars (128x128): sleek wide supercar silhouette + headlights
  {
    name: 'player_status_vehicle', size: 128, label: 'Hidden Cars (Supercar)',
    sdf: (x, y) => {
      const roof = sdPoly(x, y, [[-0.42, -0.42], [0.42, -0.42], [0.64, -0.08], [-0.64, -0.08]]);
      const wind = sdPoly(x, y, [[-0.33, -0.32], [0.33, -0.32], [0.48, -0.10], [-0.48, -0.10]]);
      const body = sdBox(x, y, 0, 0.14, 0.76, 0.24, 0.10);
      const wL = sdBox(x, y, -0.54, 0.42, 0.14, 0.14, 0.05);
      const wR = sdBox(x, y, 0.54, 0.42, 0.14, 0.14, 0.05);
      const lampL = sdBox(x, y, -0.52, 0.10, 0.14, 0.065, 0.03);
      const lampR = sdBox(x, y, 0.52, 0.10, 0.14, 0.065, 0.03);
      const grille = sdBox(x, y, 0, 0.16, 0.22, 0.075, 0.03);
      return SUB(U(roof, body, wL, wR), U(wind, lampL, lampR, grille));
    }
  },
  // Weapons & Gear: precision tactical crosshair reticle
  {
    name: 'player_status_danger', size: 64, label: 'Weapons & Gear (Crosshair)',
    sdf: (x, y) => {
      const ring = Math.abs(sdCircle(x, y, 0, 0, 0.52)) - 0.075;
      const ticks = U(
        sdSeg(x, y, 0, -0.78, 0, -0.34, 0.065),
        sdSeg(x, y, 0, 0.34, 0, 0.78, 0.065),
        sdSeg(x, y, -0.78, 0, -0.34, 0, 0.065),
        sdSeg(x, y, 0.34, 0, 0.78, 0, 0.065)
      );
      const dot = sdCircle(x, y, 0, 0, 0.12);
      return U(ring, ticks, dot);
    }
  },
  // Hidden Events / UFOs: flying saucer dome + 3 hull lights + tractor beam
  {
    name: 'player_status_overpowered_background_glow', size: 64, label: 'Hidden Events (UFO)',
    sdf: (x, y) => {
      const dome = sdCircle(x, y, 0, -0.26, 0.34);
      const saucer = sdBox(x, y, 0, -0.10, 0.74, 0.16, 0.15);
      const beam = sdPoly(x, y, [[-0.22, 0.14], [0.22, 0.14], [0.46, 0.72], [-0.46, 0.72]]);
      const beamIn = sdPoly(x, y, [[-0.12, 0.20], [0.12, 0.20], [0.28, 0.66], [-0.28, 0.66]]);
      const lights = U(
        sdCircle(x, y, -0.40, -0.10, 0.065),
        sdCircle(x, y, 0, -0.10, 0.065),
        sdCircle(x, y, 0.40, -0.10, 0.065)
      );
      return U(SUB(U(dome, saucer), lights), SUB(beam, beamIn));
    }
  },
  // Collectibles: tilted collector card with 4-point star emblem
  {
    name: 'player_status_drug_bag', size: 64, label: 'Collectibles (Star Card)',
    sdf: (x, y) => {
      const c = Math.cos(0.16), s = Math.sin(0.16);
      const rx = x * c - y * s, ry = x * s + y * c;
      const card = sdBox(rx, ry, 0.06, 0, 0.44, 0.62, 0.09);
      const back = sdBox(x + 0.14, y + 0.04, -0.08, 0, 0.38, 0.56, 0.08);
      const star = sdStar4(rx, ry, 0.06, 0, 0.27, 0.09);
      return SUB(U(card, back), star);
    }
  },
  // Activities: championship trophy cup
  {
    name: 'player_status_oxygen', size: 64, label: 'Activities (Trophy)',
    sdf: (x, y) => {
      const cup = sdPoly(x, y, [[-0.46, -0.62], [0.46, -0.62], [0.32, 0.04], [-0.32, 0.04]]);
      const hL = Math.abs(sdCircle(x, y, -0.44, -0.34, 0.20)) - 0.065;
      const hR = Math.abs(sdCircle(x, y, 0.44, -0.34, 0.20)) - 0.065;
      const stem = sdBox(x, y, 0, 0.26, 0.11, 0.24, 0.03);
      const base = sdBox(x, y, 0, 0.56, 0.42, 0.12, 0.05);
      const star = sdStar4(x, y, 0, -0.32, 0.18, 0.06);
      return SUB(U(cup, hL, hR, stem, base), star);
    }
  },
  // Remaining slots replaced with clean Journey Mod emblems so 100% of textures are original
  { name: 'player_status_fuel', size: 128, label: 'JM Badge 128', sdf: (x, y) => sdStar4(x, y, 0, 0, 0.72, 0.22) },
  { name: 'prompt_status_health', size: 32, label: 'JM Mini Diamond', sdf: (x, y) => sdDiamond(x, y, 0, 0, 0.68, 0.68) },
  { name: 'prompt_status_special_ability', size: 32, label: 'JM Mini Star', sdf: (x, y) => sdStar4(x, y, 0, 0, 0.72, 0.24) },
  { name: 'prompt_status_stamina', size: 32, label: 'JM Mini Ring', sdf: (x, y) => Math.abs(sdCircle(x, y, 0, 0, 0.56)) - 0.14 },
  { name: 'prompt_status_vehicle', size: 32, label: 'JM Mini Box', sdf: (x, y) => sdBox(x, y, 0, 0, 0.54, 0.54, 0.12) }
];

const outDir = process.argv[2] || path.join(__dirname, '..', 'build', 'icons_src');
fs.mkdirSync(outDir, { recursive: true });
for (const ic of ICONS) {
  const rgba = renderIcon(ic.size, ic.sdf);
  const dst = path.join(outDir, `${ic.name}.png`);
  savePng(dst, ic.size, rgba);
  console.log(`Generated ${ic.name}.png (${ic.size}x${ic.size}) - ${ic.label}`);
}
