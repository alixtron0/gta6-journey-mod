// Builds data/JourneyMod_data.tsv from GTA 6 community locations.json + side.h + curated safe codes.
// Usage: node tools/build_data.js <locations.json> <side.h> [out.tsv]
const fs = require('fs');
const path = require('path');

const LOCS_PATH = process.argv[2];
const SIDE_H = process.argv[3];
const OUT_TSV = process.argv[4] || path.join(__dirname, '..', 'data', 'JourneyMod_data.tsv');

if (!LOCS_PATH || !SIDE_H) {
  console.error('Usage: node tools/build_data.js <locations.json> <side.h> [out.tsv]');
  process.exit(1);
}

const locs = JSON.parse(fs.readFileSync(LOCS_PATH, 'utf8'));
const clean = s => String(s || '').replace(/[\r\n\t]+/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 220);

const SIDE_DESC = {
  'Skunk Apeology': "Read Kirk's flyer and call him from contacts; meet at night near Pelican River.",
  'Final Flush': 'Scan a #NoFlushers QR flyer with WAiNK and wait for their text to begin.',
  'Retest Freddie': "Move the container to enter Freddie's bunker and dodge his mines.",
  'McKittrick': "Read Kyle's job flyer and call him for the McKittrick Farm fumigation job.",
  "Gellhorn's Missing": 'Examine Missing Persons posters to gather clues and unlock the mission.',
  'UFO Abduction': 'Find an abandoned car with open doors and follow the alien abduction trail.',
  'Defeat Satan': 'Visit the Circles of Hell house at night when the garage is open.',
  'Mushroom Trip': 'Find the open orange container and eat the mushrooms from the carton.',
  'Scarlet Sun': 'Visit Sunshine at her aura reading stand in Grayson or the beach.',
  'Capri Cops': 'Get a 1-2 star wanted level in downtown Capri and surrender.',
  'Bring Out the Chimp': 'Talk to Dodos Rising protesters near south VCIA highway; wait for Noah.',
  'Sisters of the Sea': 'Meet Dodos Rising protesters outside Oceanarium on Catalan Key.',
  'Russo': 'Talk to Jose Bermudez by the Friends of Freedom memorial about Russo.',
  'No Paws': 'At night rescue Chase (fox costume) from police before they shoot.',
  'Stuntman': 'Help Papa Audacity shooting a stunt promo at Ocean Beach.',
};

// Extra fixed safe/bunker/keypad password hints keyed by lowercase name substring
const EXTRA_CODES = [
  ['sunrise rv', '6769'], ['kingpin bowling', '0330 / 0300'], ['brooks boatworks', '6823'],
  ['la cascara', '6969'], ['nova auto', '7777'], ['palmer fishing', '1886'],
  ['watson bay safehouse', '1819'], ['pelican valley', '0072'], ['farm fix', '2121'],
  ['biker hideout', '1982'], ['saber shipping facility', '1122'], ['saber shipping yard', '8046'],
  ['casa guardia', '1965'], ['burg outpost', '80085'], ['cottonmouth lake trailer', '44017'],
  ['belpoint shipwreck', '731997'], ['firewatch', '69185'], ['frampton island', '3612'],
  ['iaa black site', '085355'], ['brainwashing', '090607 (Login: President Russo / 0612)'],
  ['black eagle', 'Door: 789987 | Safe: 031462'], ['anthony', '120113'],
  ['evergreen cabin', '7304'], ['big day motel', '4242'], ['fleeca - ocean beach', '5228'],
];

function extractCode(name, desc) {
  const text = `${name} ${desc}`;
  const m = text.match(/(?:code|password|pin|combo|combination|keypad)[^0-9]{0,24}(\d{4,6})/i);
  if (m) return m[1];
  const low = text.toLowerCase();
  for (const [kw, code] of EXTRA_CODES) {
    if (low.includes(kw)) return code;
  }
  return '';
}

function classify(loc) {
  const t = (loc.type || '').toLowerCase();
  const k = (loc.kind || '').toLowerCase();
  const text = `${loc.name || ''} ${loc.description || ''}`.toLowerCase();
  if (t === 'side mission') return 0;
  if (t === 'safe' || k === 'safe' || k === 'bank' || t === 'bank' || k === 'kittylab' ||
      /\b(safe code|keypad code|vault|bunker)\b/.test(text)) return 1;
  if (t === 'yellow loot box' || t === 'scoop container' || t === 'treasure' || t === 'luxury watch') return 2;
  if (t === 'hidden package' || t === 'towable atm' || k === 'smash') return 3;
  if (t === 'standout vehicle') return 4;
  if (t === 'unique weapon' || t === 'weapon pickup' || t === 'clothing pickups') return 5;
  if (t === 'random event' || t === 'gang operation' || t === 'easter egg' || t === 'waink curiosity') return 6;
  if (t === 'cocaine flamingo' || t === 'doubloon' || t === 'meteorite' || t === 'magazine' || t.includes('card')) return 7;
  if (t === 'stunt jump' || t === 'under the bridge' || t === 'knife flight' || t === 'race' ||
      t === 'drone race' || t === 'parachuting' || t === 'basketball hoop') return 8;
  return -1;
}

const rows = [];
const seenIds = new Set();

// 1. Add 57 curated ground-truth side mission triggers from side.h first
const sideH = fs.readFileSync(SIDE_H, 'utf8');
const sideRe = /\{"([^"]+)",\s*"([^"]+)",\s*([-0-9.]+)f,\s*([-0-9.]+)f,\s*(\d+)\}/g;
let sm;
while ((sm = sideRe.exec(sideH)) !== null) {
  const [, id, name, wx, wy] = sm;
  seenIds.add(id);
  let desc = 'Hidden side mission trigger: approach spot to discover how to start it.';
  for (const [k, v] of Object.entries(SIDE_DESC)) {
    if (name.includes(k)) { desc = v; break; }
  }
  rows.push([id, 0, (+wx).toFixed(1), (+wy).toFixed(1), clean(name), 'Side Mission', '', clean(desc)].join('\t'));
}

// 2. Add all classified POIs from locations.json
for (const loc of locs) {
  if (!loc || !loc.id || seenIds.has(loc.id)) continue;
  const cat = classify(loc);
  if (cat < 0) continue;
  const wx = (loc.x - 512.0) * 32.0;
  const wy = (512.0 - loc.y) * 32.0;
  const name = clean(loc.name || loc.type || loc.id);
  const sub = clean(loc.type || loc.kind || '');
  const desc = clean(loc.description || '');
  const code = (cat === 1 || /\b(code|keypad|password|safe)\b/i.test(desc)) ? extractCode(name, desc) : '';
  const finalCat = (code && cat !== 0) ? 1 : cat;
  seenIds.add(loc.id);
  rows.push([loc.id, finalCat, wx.toFixed(1), wy.toFixed(1), name, sub, clean(code), desc].join('\t'));
}

fs.writeFileSync(OUT_TSV, rows.join('\n') + '\n', 'utf8');
const counts = {};
let withCodes = 0;
for (const r of rows) {
  const p = r.split('\t');
  counts[p[1]] = (counts[p[1]] || 0) + 1;
  if (p[6]) withCodes++;
}
console.log('Generated JourneyMod_data.tsv:', rows.length, 'entries,', withCodes, 'with codes');
console.log('By category:', counts);
