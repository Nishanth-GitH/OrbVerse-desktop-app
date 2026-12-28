// The results page. Every sample site, story and picture here is invented; the facts about tides are real.
const sea = (y, a, l, s, c, o) => { let d = 'M-20 ' + y; for (let x = -20 + s; x < 440; x += l) d += ' Q' + (x + l / 4) + ' ' + (y - a) + ' ' + (x + l / 2) + ' ' + y + ' T' + (x + l) + ' ' + y; return '<path d="' + d + ' V320 H-20Z" fill="' + c + '" opacity="' + (o || 1) + '"/>'; };
const sky = (a, b) => '<defs><linearGradient id="s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="' + a + '"/><stop offset="1" stop-color="' + b + '"/></linearGradient></defs><rect width="400" height="300" fill="url(#s)"/>';
const disc = (x, y, r, c, o) => '<circle cx="' + x + '" cy="' + y + '" r="' + r + '" fill="' + c + '" opacity="' + (o || 1) + '"/>';
const box = (x, y, w, h, c, r) => '<rect x="' + x + '" y="' + y + '" width="' + w + '" height="' + h + '" rx="' + (r || 0) + '" fill="' + c + '"/>';
const shape = (d, c, o) => '<path d="' + d + '" fill="' + c + '" opacity="' + (o || 1) + '"/>';
const line = (d, c, w) => '<path d="' + d + '" fill="none" stroke="' + c + '" stroke-width="' + w + '" stroke-linecap="round" stroke-linejoin="round"/>';
const boat = (x, y, k, hull, sail) => '<g transform="translate(' + x + ' ' + y + ') scale(' + k + ')">' + shape('M-46 0 H46 C40 16 30 22 20 22 H-24 C-36 22 -44 12 -46 0Z', hull) + shape('M-2 -8 V-92 C22 -66 36 -38 38 -8Z', sail) + shape('M-8 -8 V-76 C-24 -52 -34 -30 -36 -8Z', sail, .7) + '</g>';
const tower = (x, y, k, a, b) => '<g transform="translate(' + x + ' ' + y + ') scale(' + k + ')">' + shape('M-17 0 L-11 -104 H11 L17 0Z', a) + shape('M-15 -36 L-13.200 -66 H13.200 L15 -36Z', b) + box(-15, -110, 30, 6, b, 2) + box(-8, -126, 16, 16, '#FFE2A8', 1) + shape('M-11 -126 C-8 -138 8 -138 11 -126Z', b) + '</g>';
const PICS = {
  quay: sky('#1B2440', '#D98A6A') + disc(292, 170, 34, '#FFD9A0') + shape('M0 190 C60 168 120 176 176 190 V230 H0Z', '#2C2B45') + sea(190, 3, 80, 0, '#4A3B58') + line('M262 206 H322 M250 220 H334 M270 236 H310', '#FFCF9A', 3) + tower(84, 186, 1.05, '#F1E6DA', '#A8463F') + sea(236, 5, 110, 30, '#2A2844') + boat(214, 222, .62, '#17182C', '#F4E3CF') + sea(266, 6, 130, -20, '#191A30'),
  spring: sky('#0A1424', '#24405C') + disc(286, 82, 46, '#F3EBD3') + disc(272, 72, 8, '#DDD2B4') + disc(300, 98, 5, '#DDD2B4') + sea(150, 7, 120, 10, '#2E5674') + line('M268 164 H306 M258 178 H316 M272 192 H300', '#E8DDBE', 3) + sea(186, 8, 140, -30, '#1F4260') + box(0, 128, 96, 172, '#56504C') + [0, 1, 2, 3, 4, 5, 6].map((i) => box(74, 142 + i * 22, i % 2 ? 12 : 20, 3, '#E9E2D4')).join('') + sea(224, 9, 150, 40, '#143049'),
  mud: sky('#C9D3D2', '#EFE3CF') + shape('M0 150 C90 138 210 146 400 134 V300 H0Z', '#B9A88E') + shape('M150 300 C176 240 120 214 196 186 C246 168 220 156 268 146 C262 164 300 170 252 196 C196 224 262 250 240 300Z', '#8FA9AE') + shape('M0 214 C110 196 160 236 400 210 V300 H0Z', '#A08C70', .55) + '<g transform="rotate(-13 112 212)">' + boat(112, 208, .95, '#33424A', 'none') + line('M112 200 V104', '#33424A', 4) + '</g>' + line('M322 236 V160 M322 176 L350 200', '#6B5C48', 4),
  chart: box(0, 0, 400, 300, '#EDE6D6') + [1, 2, 3, 4, 5, 6].map((i) => line('M30 ' + (i * 42 + 2) + ' H370', '#D3C8B2', 1.5)).join('') + [1, 2, 3, 4, 5, 6, 7].map((i) => line('M' + (i * 48 + 8) + ' 26 V274', '#DDD3BF', 1)).join('') + line('M30 206 C62 206 66 74 104 74 C142 74 146 226 184 226 C222 226 226 92 262 92 C298 92 304 212 370 212', '#1F4260', 6) + disc(104, 74, 9, '#B8433A') + disc(262, 92, 9, '#B8433A'),
  boats: sky('#A9CBD6', '#F6E7D0') + shape('M0 160 C80 130 160 150 240 142 C300 136 350 146 400 138 V180 H0Z', '#7FA0A4') + sea(170, 3, 90, 0, '#6E9BA6') + boat(96, 196, .8, '#8B2F3C', '#FFF8EC') + boat(296, 186, .55, '#22404B', '#F7E2BE') + boat(204, 220, 1.02, '#1D3540', '#FFFFFF') + sea(238, 6, 120, 24, '#4F7F8E', .92),
  machine: box(0, 0, 400, 300, '#26211C') + box(40, 34, 320, 12, '#8A6A3C', 6) + [[92, 100, 34], [166, 134, 24], [232, 92, 40], [312, 128, 28]].map((c) => disc(c[0], c[1], c[2], '#C79A55') + disc(c[0], c[1], c[2] - 9, '#26211C') + disc(c[0], c[1], 6, '#E8C58A') + line('M' + c[0] + ' 46 V' + (c[1] - c[2]), '#6E5532', 4)).join('') + line('M58 100 V214 M126 100 C126 160 142 160 142 134 M190 134 C190 176 192 160 192 92 M272 92 C272 170 284 172 284 128 M340 128 V214', '#E9DCC4', 2.500) + box(48, 214, 304, 52, '#EFE4CC', 6) + line('M62 244 C84 244 86 226 108 226 C130 226 132 254 154 254 C176 254 178 230 200 230 C222 230 224 252 246 252 C268 252 270 228 292 228 C314 228 318 244 338 244', '#1F4260', 3),
  gauge: sky('#3B5560', '#8FB0B2') + sea(190, 6, 110, 0, '#4B7A80') + box(168, 24, 64, 276, '#F4EFE2', 4) + [0, 1, 2, 3, 4, 5, 6, 7, 8].map((i) => box(i % 2 ? 200 : 168, 40 + i * 26, 32, 13, '#17242A')).join('') + sea(212, 8, 140, 20, '#2F5C66', .94) + sea(250, 6, 120, -30, '#214650'),
  swell: box(0, 0, 400, 300, '#E9C9A6') + disc(300, 84, 40, '#D9694A') + sea(120, 14, 170, 0, '#D59C7C') + sea(154, 16, 190, -50, '#9C7480') + sea(190, 18, 180, 30, '#5E5A7C') + sea(228, 18, 200, -20, '#35406A') + sea(264, 14, 170, 40, '#1D2850'),
  light: sky('#0C1220', '#2B3B5E') + shape('M212 74 L400 14 V120Z', '#FFE2A8', .28) + shape('M212 74 L0 26 V122Z', '#FFE2A8', .16) + shape('M110 300 C130 236 180 214 214 214 C262 214 310 244 330 300Z', '#141A2A') + tower(212, 222, 1.12, '#E9E3DA', '#B8433A') + sea(268, 6, 120, 0, '#1A2742'),
  pier: sky('#E7D9C9', '#C5CEDA') + sea(150, 3, 100, 0, '#A9B8C6') + [0, 1, 2, 3, 4, 5, 6].map((i) => { const k = 1 - i * .125; return box(28 + i * 52 - i * i * 1.800, 196 - 118 * k, 17 * k, 150 * k, '#3D3A44', 3); }).join('') + box(0, 64, 330, 11, '#4C4853', 4) + sea(212, 5, 120, 20, '#8FA1B5', .9) + sea(250, 6, 140, -10, '#7488A0'),
  moons: box(0, 0, 400, 300, '#101318') + [56, 128, 200, 272, 344].map((x, i) => (i % 4 === 0 ? '<circle cx="' + x + '" cy="104" r="23" fill="none" stroke="#F0E8D2" stroke-width="1.500" opacity=".55"/>' : i === 2 ? disc(x, 104, 24, '#F0E8D2') : disc(x, 104, 24, '#262B36') + shape('M' + x + ' 80 A24 24 0 0 ' + (i === 1 ? 1 : 0) + ' ' + x + ' 128Z', '#F0E8D2'))).join('') + line('M' + Array.from({ length: 337 }, (_, i) => (i + 32) + ' ' + (186 - (12 + 20 * Math.pow(Math.cos((i - 24) / 144 * Math.PI), 2)) * Math.cos((i - 24) / 18 * 2 * Math.PI)).toFixed(1)).join(' L'), '#7FB0FF', 2.500),
  town: sky('#F2C9A0', '#F7E9D6') + [[0, 96, '#B65C45'], [62, 118, '#E8D3B0'], [122, 84, '#4F6F78'], [184, 108, '#D9A25E'], [246, 92, '#8C4A4A'], [308, 116, '#E4DAC6'], [360, 88, '#5E7A6A']].map((h) => box(h[0], h[1], 58, 204 - h[1], h[2]) + shape('M' + (h[0] - 3) + ' ' + h[1] + ' L' + (h[0] + 29) + ' ' + (h[1] - 26) + ' L' + (h[0] + 61) + ' ' + h[1] + 'Z', '#5B3B34') + [0, 1].map((a) => [0, 1].map((b) => box(h[0] + 12 + a * 22, h[1] + 18 + b * 34, 12, 18, '#2C2A33', 2)).join('')).join('')).join('') + box(0, 200, 400, 14, '#6A625C') + sea(222, 4, 90, 10, '#5D8590') + sea(254, 5, 120, -20, '#3F6874')
};
const pic = (n) => 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 300" preserveAspectRatio="xMidYMid slice">' + PICS[n] + '</svg>');

const POOL = [
  { id: 'tide', name: 'Tidelines', d: 40, text: 'Every harbour runs on two clocks. One hangs in the station. The other is the water, and high tide loses about fifty minutes a day.', links: ['Tide tables', 'Moon phases', 'Reading a chart', 'About'] },
  { k: 'why', name: 'Commonplace', host: 'commonplace.example', path: '/tide', icon: 'book-open', hue: 'Purple', d: 9, title: 'Tide, the rise and fall of the sea', text: 'Tides are caused by the pull of the moon and the sun on the turning earth. Most harbours see two high tides and two low tides a day.', more: 'The moon pulls hardest on the water that faces it, and the earth turns under that bulge. That is why most coasts see high water about every twelve hours and twenty-five minutes.' },
  { k: 'table', name: 'Northaven Harbour', host: 'northaven-harbour.example', path: '/tides', icon: 'anchor', hue: 'Cyan', d: 0, title: 'Tide times for Northaven harbour', text: 'High water today is at 06:42 and 19:08. Times are for the south quay. Add an hour for the inner harbour at neap tides.', more: 'The harbour office measures the height at the south quay every ten minutes. The gate to the inner basin opens two hours before high water and shuts an hour after it.' },
  { k: 'spring', name: 'Night sky diary', host: 'nightskydiary.example', path: '/spring-and-neap', icon: 'moon', hue: 'Blue', d: 96, title: 'Spring tides and neap tides, drawn simply', text: 'When the sun and the moon line up, their pull adds together and harbours see the highest tides. A week later they work against each other.', more: 'Spring tides have nothing to do with the season. They come twice a month, a day or two after the new moon and the full moon.' },
  { k: 'berth', name: 'Slack water', host: 'slackwater.example', path: '/leaving-on-the-tide', icon: 'sailboat', hue: 'Green', d: 21, title: 'How to leave a harbour on the tide', text: 'Work back from high water, not forward from breakfast. A short checklist for small boats in harbours that dry out.', more: 'Find the depth over the sill, add what your boat draws, and leave half a metre for the swell. If the sum is close, wait for the next tide.' },
  { k: 'machine', name: 'The Brass Room', host: 'brassroom.example', path: '/tide-machine', icon: '', hue: 'Orange', d: 410, title: 'The machine that drew the tides', text: 'In the 1870s William Thomson built a set of pulleys that could draw a year of tides for any harbour in an afternoon.', more: 'Each pulley stood for one pull on the sea: the moon, the sun, the tilt of an orbit. A single cord ran over all of them and moved a pen.' },
  { k: 'sky', name: 'Coast weather', host: 'coastweather.example', path: '/northaven', icon: '', hue: 'Blue', d: 0, title: 'Northaven weather, hour by hour', text: 'Cloud until the evening, then clearing. Weather and wind for Northaven, with the sea state outside the harbour.', more: 'The next front arrives on Wednesday. Expect showers, and gusts of thirty knots on the outer wall.' },
  { k: 'boats', name: 'Slack water', host: 'slackwater.example', path: '/sea-weather', icon: 'sailboat', hue: 'Green', d: 5, title: 'Read a sea weather forecast before you go', text: 'Four numbers decide a small boat’s day. How to find them in the Northaven weather, and when to stay in.', more: 'Look at the wind first, then its direction against the tide. Wind over tide makes a short, steep sea.' },
  { k: 'mend', name: 'The long table', host: 'longtable.example', path: '/boat-repair', icon: '', hue: 'Pink', d: 17, title: 'Boat repair in Northaven: who fixes what', text: 'Thirty owners compare the yards. The short version: book hull work before March, and ask for the price in writing.', more: 'Most yards lift boats on the spring tides, so the calendar fills two weeks at a time.' },
  { k: 'hull', name: 'Harbour office', host: 'northaven-harbour.example', path: '/yards', icon: 'anchor', hue: 'Cyan', d: 80, title: 'Lifting out and boat repair at Northaven', text: 'The crane takes boats of up to twelve tonnes. Repair berths are booked by the day at the harbour office.', more: 'Bring the boat’s weight and the position of its lifting points.' },
  { id: 'maps', name: 'Old maps', d: 300, text: 'Survey sheets of the coast, with harbour depths and tide marks as they were measured in 1890.' },
  { id: 'ferry', name: 'Ferry', d: 3, text: 'Foot passengers board first, from the lower gate. Sailings move with the tide, so check the board on the harbour wall.' },
  { id: 'film', name: 'Slow boat', d: 58, text: 'A film of one night at sea, from the last light in the harbour to the first snow in the north.' },
  { id: 'kiln', name: 'Kiln', d: 12, text: 'Stoneware jugs, bowls and bottles, thrown and fired to order in small batches.' },
  { id: 'north', name: 'Winter, 64° north', d: 200, text: 'A photo series from one winter in the north, taken in the four hours of daylight.' },
  { id: 'wave', name: 'Longwave', d: 1, text: 'Tonight’s radio programme, and how to hear a station from another country after dark.' },
  { id: 'grid', name: 'Quiet grid', d: 150, text: 'Four short rules for page grids: name the columns, let content set the rows, put the gap in one place.' },
  { id: 'rye', name: 'Baker’s clock', d: 30, text: 'Day two of a rye bread. What the starter should smell like, and when to light the oven.' }
];
const KNOW = {
  tide: { of: /\btides?\b|high water|low water/, art: 'spring', name: 'Tide', kind: 'The rise and fall of the sea', text: 'The moon and the sun pull on the oceans while the earth turns. The water rises and falls along every coast, usually twice a day.', facts: [['Caused by', 'Moon and sun'], ['Between two highs', '12 h 25 min'], ['Largest range', 'Bay of Fundy, 16 m'], ['Highest', 'New and full moon']], from: 'why',
    asks: [['Why do tides change every day?', 'The moon moves on a little while the earth turns once, so each high water comes about fifty minutes later than the day before.', 'why'], ['What is a neap tide?', 'A smaller tide. It comes when the sun and the moon pull at right angles, about a week after a spring tide.', 'spring'], ['Can you predict a tide years ahead?', 'Yes. The pulls repeat in known cycles, so harbours print their tables long in advance. Wind and air pressure still move the real height a little.', 'machine']] }
};
const PICTURES_OF = [['quay', 'Last light on the south quay', 'northaven-harbour.example', 1.5, 'table'], ['spring', 'Spring tide at the harbour wall', 'nightskydiary.example', 1.25, 'spring'], ['mud', 'Waiting for the water', 'slackwater.example', 1.4, 'berth'], ['chart', 'Two high waters, one lunar day', 'tidelines.example', 1.33, 'tide'], ['boats', 'Three boats, going out', 'slackwater.example', 1.6, 'berth'], ['machine', 'Thomson’s tide machine', 'brassroom.example', 1.33, 'machine'], ['light', 'The light at Northaven', 'northaven-harbour.example', 1.2, 'table'], ['swell', 'Swell, screenprint', 'nightskydiary.example', 1.5, 'spring'], ['gauge', 'Reading the tide board', 'commonplace.example', 1.1, 'why'], ['pier', 'Old pier, low water', 'oldmaps.example', 1.45, 'maps'], ['town', 'Harbour street', 'northaven-harbour.example', 1.55, 'table'], ['moons', 'Moon above, tide below', 'commonplace.example', 1.3, 'why']];
const FILMS = [['swell', 'Why the sea rises twice a day', 'Night sky diary', '6:12', '2 months ago', 'spring'], ['machine', 'Watch a brass machine draw a tide', 'The Brass Room', '11:40', 'Last year', 'machine'], ['boats', 'Leaving harbour at first light', 'Slack water', '18:05', '3 weeks ago', 'berth'], ['mud', 'Six hours of tide in one minute', 'Northaven Harbour', '1:02', '5 days ago', 'table'], ['light', 'A night in the lighthouse', 'Slow boat', '42:18', '4 months ago', 'film'], ['chart', 'Read a tide table in five steps', 'Tidelines', '4:47', 'Last month', 'tide']];
const STORIES = [['town', 'Northaven raises its harbour wall by half a metre', 'The work starts in March and stops for the spring tides.', 'Northaven Post', 2, 'table'], ['spring', 'Highest tides of the year expected this week', 'Harbours along the coast are moving boats to deeper water.', 'Coast Weekly', 5, 'spring'], ['gauge', 'A tide gauge from 1859 is running again', 'Volunteers spent two winters on its clockwork.', 'The Brass Room', 26, 'machine'], ['pier', 'Old pier to open for walks at low water', 'A guide will lead groups of twelve out to the last post.', 'Northaven Post', 49, 'maps']];
const SPOTS = [['Quayside Boatyard', 'Boat repair', '4.8', 'Open until 18:00', '12 Quay Street', '0.4 km', 'anchor', 'Cyan'], ['Salt Road Sails', 'Sailmaker and repairs', '4.6', 'Open until 17:00', '40 Salt Road', '1.1 km', 'sailboat', 'Green'], ['North Basin Marine', 'Engines and boat repair', '4.3', 'Opens at 9:00 tomorrow', 'Unit 3, North Basin', '2.6 km', 'ship', 'Blue']];
const SLIPS = [[/\bharbor tieds\b|\bharbour tieds\b|\bharbuor tides\b|\bharbour tidse\b|\bharbour tids\b/i, 'harbour tides'], [/\btied tables?\b/i, 'tide tables'], [/\bsourdoh\b/i, 'sourdough']];
const SHOWS = [['AI', 'ai'], ['All', ''], ['Images', 'images'], ['Videos', 'videos'], ['News', 'news']];
const RANGES = { 'Past day': 1, 'Past week': 7, 'Past month': 31, 'Past year': 366 };
const UNITS = { km: ['length', 1000, 'kilometres'], m: ['length', 1, 'metres'], cm: ['length', .01, 'centimetres'], miles: ['length', 1609.344, 'miles'], mile: ['length', 1609.344, 'miles'], ft: ['length', .3048, 'feet'], feet: ['length', .3048, 'feet'], inches: ['length', .0254, 'inches'], kg: ['mass', 1, 'kilograms'], g: ['mass', .001, 'grams'], lb: ['mass', .45359237, 'pounds'], oz: ['mass', .028349523, 'ounces'], knots: ['speed', .514444, 'knots'], mph: ['speed', .44704, 'miles an hour'], kmh: ['speed', .277778, 'kilometres an hour'] };
const HOURS = [[6, 7], [8, 7], [10, 9], [12, 11], [14, 12], [16, 11], [18, 9], [20, 8], [22, 6]];
const ago = (d) => (d === 0 ? 'Today' : d === 1 ? 'Yesterday' : d < 7 ? d + ' days ago' : d < 14 ? 'Last week' : d < 45 ? Math.round(d / 7) + ' weeks ago' : d < 365 ? Math.round(d / 30.4) + ' months ago' : 'Over a year ago');
const cap = (t) => t.charAt(0).toUpperCase() + t.slice(1);
const show = (n) => { const r = Math.abs(n) >= 1e15 || (n !== 0 && Math.abs(n) < 1e-6) ? n.toPrecision(6) : String(+n.toFixed(Math.abs(n) < 1 ? 6 : 4)); const [a, b] = r.split('.'); return /e/.test(r) ? r : a.replace(/\B(?=(\d{3})+(?!\d))/g, ',') + (b ? '.' + b : ''); };
// Sums without eval: numbers, + - * / ^ %, and brackets.
const sum = (t) => {
  const k = t.replace(/[×x]/g, '*').replace(/÷/g, '/').replace(/−/g, '-').replace(/,/g, '').match(/\d+\.?\d*|\.\d+|[-+*/^%()]/g) || []; let i = 0;
  const atom = () => { const c = k[i++]; if (c === '(') { const v = plus(); if (k[i++] !== ')') return NaN; return v; } if (c === '-') return -power(); if (c === '+') return power(); return c === undefined || /[-+*/^%()]/.test(c) ? NaN : parseFloat(c); };
  const tail = () => { let v = atom(); while (k[i] === '%') { i++; v /= 100; } return v; };
  const power = () => { const v = tail(); if (k[i] === '^') { i++; return Math.pow(v, power()); } return v; };
  const times = () => { let v = power(); while (k[i] === '*' || k[i] === '/') { const o = k[i++], b = power(); v = o === '*' ? v * b : v / b; } return v; };
  const plus = () => { let v = times(); while (k[i] === '+' || k[i] === '-') { const o = k[i++], b = times(); v = o === '+' ? v + b : v - b; } return v; };
  const v = plus(); return i === k.length && isFinite(v) ? v : null;
};
const one = (n, t) => (n === 1 ? t.replace('feet', 'foot').replace('inches', 'inch').replace(/^miles an/, 'mile an').replace(/^kilometres an/, 'kilometre an').replace(/s$/, '') : t);
const quick = (q) => {
  const t = q.trim().toLowerCase().replace(/=$/, '').trim();
  const deg = t.match(/^(-?[\d.]+)\s*°?\s*([cf])\s+(?:in|to)\s+°?([cf])$/);
  if (deg && deg[2] !== deg[3] && isFinite(+deg[1])) { const n = +deg[1]; return { sum: true, ask: show(n) + ' °' + deg[2].toUpperCase() + ' =', big: show(+(deg[2] === 'c' ? n * 9 / 5 + 32 : (n - 32) * 5 / 9).toFixed(1)), unit: '°' + deg[3].toUpperCase() }; }
  if (!/^\d+([-/])\d+\1\d+$/.test(t) && /^[\d\s.,+\-−*x×/÷^%()]+$/.test(t) && /\d\s*[+\-−*x×/÷^%]\s*[\d(.]?/.test(t)) { const v = sum(t); if (v !== null) return { sum: true, ask: q.trim().replace(/=$/, '').replace(/\*/g, '×').replace(/\//g, '÷') + ' =', big: show(v) }; }
  const u = t.match(/^([\d.,]+)\s*([a-z]+)\s+(?:in|to)\s+([a-z]+)$/);
  if (u && UNITS[u[2]] && UNITS[u[3]] && UNITS[u[2]][0] === UNITS[u[3]][0]) { const n = parseFloat(u[1].replace(/,/g, '')); if (isFinite(n)) return { sum: true, ask: show(n) + ' ' + one(n, UNITS[u[2]][2]) + ' =', big: show(n * UNITS[u[2]][1] / UNITS[u[3]][1]), unit: one(n * UNITS[u[2]][1] / UNITS[u[3]][1], UNITS[u[3]][2]) }; }
  const w = t.match(/^weather(?: in)?\s*(.*)$/) || t.match(/^(.+) weather$/);
  return w ? { sky: true, place: (w[1] || 'Northaven').split(' ').map(cap).join(' ') } : null;
};

const RES = {
  // "s:harbour tides" is everything, "s:harbour tides~~images" one kind. The kind is part of the address, so Back works.
  asked(id) { const [q, kind, ...then] = id.slice(2).split('~~'); return { q, kind: kind || '', then }; }, // then: the follow-ups on the AI tab
  seek2(q, kind) { const t = q.trim().replace(/~~+/g, '~'); if (t) this.go('s:' + t + (kind ? '~~' + kind : '')); },
  spot(k) { return POOL.find((x) => x.k === k || x.id === k); },
  leaf(k) { // the page behind a sample result
    const r = this.spot(k); if (r) return { host: r.host, path: r.path, title: r.title, paras: [r.text, r.more] };
    const [n, q] = k.split('~'), t = this.fill(q)[+n]; return { host: t.host, path: t.path, title: t.title, paras: [t.text, 'This page is made up, like every site in this prototype. A real result would open here.'] };
  },
  fill(q) {
    const t = q.trim(), slug = '/' + t.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
    return [['Commonplace', 'commonplace.example', 'book-open', 'Purple', 14, cap(t) + ', explained simply', 'What people mean by ' + t + ', where the idea comes from, and three things that are easy to get wrong.'],
      ['First steps', 'firststeps.example', '', 'Orange', 60, 'Where to start with ' + t, 'A short path for beginners: what to read first, what to skip, and how to tell when you know enough about ' + t + '.'],
      ['The long table', 'longtable.example', '', 'Pink', 4, 'What do you wish you had known about ' + t + '?', 'Forty answers from people who have done it. The one that comes up most: take your time at the start.'],
      ['Northaven Library', 'library.example', '', 'Green', 220, 'Books and papers on ' + t, 'Eleven titles on ' + t + ' that you can borrow, and two that you can read online tonight.'],
      ['Field notes', 'fieldnotes.example', 'file', 'Blue', 120, 'A year of ' + t + ', in notes', 'Twelve months, one page each. What changed, what stayed, and what I would do again.']]
      .map((r, i) => ({ k: i + '~' + t, name: r[0], host: r[1], path: slug, icon: r[2], hue: r[3], d: r[4], title: r[5], text: r[6] }));
  },
  search(q) {
    const words = q.toLowerCase().split(/[^a-z0-9’'°]+/).filter((x) => x.length > 2 && !['the', 'and', 'for', 'how', 'why', 'what'].includes(x)).map((x) => x.replace(/s$/, ''));
    if (!words.length || /^[^aeiouy\d\s]{4,}$/i.test(q.trim())) return { words, list: [] };
    const all = POOL.map((x) => { const s = x.id && SITES[x.id]; return Object.assign({}, x, s ? { k: x.id, host: s.host, path: s.path, icon: s.icon, hue: TILE[x.id], title: s.title } : {}); });
    const score = (x) => { const t = (x.title + ' ' + x.name + ' ' + x.host).toLowerCase(), b = x.text.toLowerCase(); return words.reduce((n, w) => n + (t.includes(w) ? 3 : 0) + (b.includes(w) ? 1 : 0), 0) + (words.every((w) => (t + ' ' + b).includes(w)) ? 5 : 0); };
    const got = all.map((x, i) => [x, score(x), i]), top = Math.max(...got.map((x) => x[1])), hits = got.filter((x) => x[1] > 0 && x[1] >= top * .35).sort((a, b) => b[1] - a[1] || a[2] - b[2]).map((x) => x[0]);
    return { words, list: hits.length >= 4 || /weather|repair|near me/i.test(q) ? hits : hits.concat(this.fill(q)) };
  },
  lit(text, words) { // the words that were asked for stand out
    if (!words.length) return [{ t: text, ink: 'inherit' }];
    const re = new RegExp('(' + words.map((w) => w.replace(/[^a-z0-9’'°]/g, '')).filter(Boolean).join('|') + ')', 'i');
    return text.split(/(\s+|[.,:;!?]+(?=\s|$))/).filter(Boolean).reduce((o, t) => { const ink = re.test(t) ? 'var(--ink)' : 'inherit', l = o[o.length - 1]; if (l && (l.ink === ink || !t.trim())) l.t += t; else o.push({ t, ink }); return o; }, []);
  },
  rowsOf(list, wide, tall, gap) { // pictures in even rows, each row exactly as wide as the page
    const rows = []; let row = [], a = 0;
    list.forEach((x, i) => { row.push([x, i]); a += x[3]; const h = (wide - gap * (row.length - 1)) / a; if (h <= tall || i === list.length - 1) { const H = Math.min(Math.floor(h), Math.round(tall * 1.15)); rows.push({ h: H, row: row.map((r) => ({ x: r[0], i: r[1], w: Math.floor(H * r[0][3]) })) }); row = []; a = 0; } });
    return rows;
  },
  resultMenu(k) {
    const at = this.at(this.cur()), r = this.found2(at).find((x) => x.k === k); if (!r) return [];
    return [['Open in a new tab', '', () => this.aside({ id: this.linkOf(r) })], ['Copy link', ''], 0, ['More from ' + r.name, '', () => this.seek2(this.asked(at).q.replace(/\s*site:\S+/, '') + ' site:' + r.host)], ['Hide this site from results', '', () => { const barred = this.state.barred; this.setState({ barred: barred.concat(r.host), panel: null }); this.say('Hidden ' + r.name, { barred }); }]];
  },
  linkOf(r) { return SITES[r.k] ? r.k : 'r:' + r.k; },
  found2(id) { // what the page shows now, after the filters
    if (id[0] !== 's') return [];
    let { q } = this.asked(id); const fix = !this.state.asIs && SLIPS.find((s) => s[0].test(q)); if (fix) q = q.replace(fix[0], fix[1]);
    const site = q.match(/\bsite:(\S+)/), bare = q.replace(/\bsite:\S+/, '').trim(), days = RANGES[this.opt('stime')];
    return this.search(bare || q).list.filter((x) => !this.state.barred.includes(x.host) && (!site || x.host === site[1]) && (!days || x.d <= days));
  },
  results(id, d, w, first) {
    const st = this.state, { q, kind } = this.asked(id), fix = !st.asIs && SLIPS.find((s) => s[0].test(q)), real = fix ? q.replace(fix[0], fix[1]) : q, bare = real.replace(/\bsite:\S+/, '').trim() || real;
    const { words } = this.search(bare), priv = st.win === 'priv', W = this.win(), wide = w >= 1040, tight = w < 700;
    const box = Math.min(1136, w - (tight ? 32 : 64)), lead = tight ? 0 : wide ? 152 : 64, main = wide ? 648 : box - lead, side = wide ? box - lead - main - 48 : 0;
    const list = this.found2(id), isAi = kind === 'ai', busy = st.loading && first && !isAi, down = !!st.down, on = first && this.mid(), rows = this.matches(), time = this.opt('stime');
    const quickly = !kind && !busy && !down ? quick(bare) : null, any = !down && !busy, tile = (h) => HUES[h][d] + (d ? '26' : '1C');
    const know = any && !kind && !quickly && list.length ? KNOW[Object.keys(KNOW).find((k) => KNOW[k].of.test(bare.toLowerCase()))] : null;
    const near = any && !kind && !quickly && /\b(near me|northaven|repair|open now)\b/.test(bare.toLowerCase()) && !/tide|weather/.test(bare.toLowerCase());
    const face = (r, i) => {
      const link = this.linkOf(r), tab = !priv && W.tabs.find((t) => t.k !== W.cur && this.at(t) === link), been = !priv && !tab && !!SITES[r.k] && st.hist.includes(r.k), at = first && st.mark === i;
      return { ic: r.icon ? icon(r.icon) : null, letter: r.icon ? '' : r.name.replace(/^The /, '')[0].toUpperCase(), tint: tile(r.hue || 'Gray'), ink: HUES[r.hue || 'Gray'][d], name: r.name, host: r.host, title: r.title, when: ago(r.d), big: i === 0 && !near && !quickly, size: i === 0 && !near && !quickly && !tight ? '24px' : '18px', line: i === 0 && !near && !quickly && !tight ? '30px' : '25px', bits: this.lit(r.text, words), tab: !!tab, been, bg: at ? 'var(--fill)' : 'transparent', on: at ? 'true' : 'false',
        run: (e) => { if ((e && (e.ctrlKey || e.metaKey)) || this.opt('snew')) this.aside({ id: link }); else this.go(link); }, jump: () => tab && this.pick(tab.k), menu: (e) => this.menuAt(e, 'res:' + r.k), more: 'More about ' + r.name, held: st.panel === 'ctx' && st.of === 'res:' + r.k ? 'true' : 'false',
        links: i === 0 && r.links && !near ? r.links.slice(0, tight ? 3 : 4).map((t) => ({ t, run: () => this.go(link) })) : [], hasLinks: i === 0 && !!r.links && !near };
    };
    const faces = list.map(face), open = (k) => this.go(SITES[k] ? k : 'r:' + k), seenArt = know || /harbour|sea|boat|coast|moon|quay/.test(bare.toLowerCase()), arts = seenArt ? PICTURES_OF : [];
    const shot = kind === 'images' && st.shot >= 0 && arts[st.shot], paneW = shot && w >= 900 ? 340 : 0, gridW = box - (paneW ? paneW + 32 : 0), tall = tight ? 120 : 190;
    const picture = (x, i, width, h) => ({ src: pic(x[0]), alt: x[1], host: x[2], w: width + 'px', h: h + 'px', ring: shot && st.shot === i ? '0 0 0 3px var(--base), 0 0 0 5px var(--ink)' : 'none', run: () => (kind ? this.setState({ shot: st.shot === i ? -1 : i }) : this.setState({ shot: -1 }, () => this.seek2(real, 'images'))) });
    const none = any && !quickly && !isAi && (kind === 'images' ? !arts.length : kind ? !seenArt : !list.length && !near), strip = this.rowsOf(PICTURES_OF.filter((x) => !know || x[0] !== know.art).slice(0, tight ? 3 : 4), main, 136, 10)[0];
    const say = !none ? '' : time !== 'Any time' ? 'Nothing from the ' + time.toLowerCase() : 'Nothing found for “' + real + '”';
    const nap = HOURS.map((h, i) => [Math.round(20 + i * (main - 40) / (HOURS.length - 1)), Math.round(84 - (h[1] - 5) * 9)]);
    const curve = nap.reduce((s, p, i) => (i ? s + ' C' + Math.round((nap[i - 1][0] + p[0]) / 2) + ' ' + nap[i - 1][1] + ' ' + Math.round((nap[i - 1][0] + p[0]) / 2) + ' ' + p[1] + ' ' + p[0] + ' ' + p[1] : 'M' + p[0] + ' ' + p[1]), '');
    return {
      q, on, off: !on, list: on && rows.length > 0, field: on ? 'var(--sel)' : 'var(--fill)', wake: () => { this.byUser = true; this.setState(this.calm({ focus: true, q, sel: 0 })); }, wipe: (e) => { e.preventDefault(); this.setState({ q: '', typed: true, sel: 0 }); }, canWipe: on && !!st.q,
      home: () => this.go('new'), dark: !!d && !tight && wide, light: !d && wide, small: !wide,
      box: box + 'px', lead: lead + 'px', main: main + 'px', side: side + 'px', edge: tight ? '12px 16px 0' : '20px 32px 0', headH: tight ? '44px' : '52px', fieldLead: tight ? '40px' : lead + 'px', full: kind === 'images' || kind === 'videos' ? box + 'px' : main + 'px', fullLead: kind === 'images' || kind === 'videos' ? '0px' : lead + 'px', gap: tight ? '24px' : '34px',
      kinds: SHOWS.map((s) => Object.assign(this.seg(s[0], kind === s[1], () => { this.setState({ shot: -1 }); this.seek2(q, s[1]); }), { bg: kind === s[1] ? 'var(--fill)' : 'transparent' })),
      timed: time !== 'Any time' && !isAi, time, untime: () => this.write('stime', 'Any time'), filter: (e) => { const r = e && e.currentTarget && e.currentTarget.getBoundingClientRect && this.root ? e.currentTarget.getBoundingClientRect().right - this.root.getBoundingClientRect().left : (w - box) / 2 + lead + main; this.setState(this.calm({ panel: st.panel === 'sift' ? null : 'sift', x: Math.max(8, Math.round(r - 344)) })); }, filterOn: st.panel === 'sift' ? 'true' : 'false', filterBg: st.panel === 'sift' ? 'var(--fill)' : 'transparent',
      isAi: isAi && !down, sifts: !isAi, ai: isAi ? this.aiVals(id, d, w, first, { wide, tight, mainN: main }) : { turns: [] },
      busy, bones: busy ? [0, 1, 2, 3].map((i) => ({ a: ['62%', '48%', '70%', '54%'][i], b: ['96%', '100%', '92%', '98%'][i], c: ['70%', '58%', '82%', '44%'][i] })) : [], bonesSide: busy && wide && !kind,
      down, downAi: isAi && down && st.down !== 'net', retry: () => { if (isAi) return this.retell(); this.setState({ down: '', loading: true }); this.settle(450); }, downTitle: st.down === 'net' ? 'You’re offline' : isAi ? 'AI isn’t answering' : 'Search isn’t answering', downText: st.down === 'net' ? 'Results come back when you’re connected again.' : isAi ? 'The search results still work. Try again in a moment.' : 'The rest of Orbverse still works. Try again in a moment.',
      mine: down ? POOL.filter((x) => x.id && st.hist.includes(x.id)).map((x) => ({ x, s: SITES[x.id] })).filter((o) => words.some((v) => (o.s.title + ' ' + o.x.name + ' ' + o.x.text).toLowerCase().includes(v))).slice(0, 4).map((o) => ({ ic: icon(o.s.icon), title: o.s.title, host: o.s.host, run: () => this.go(o.x.id) })) : [], hasMine: down && !priv && !isAi,
      none, say, hint: time !== 'Any time' ? 'Older pages may have it.' : 'Check the spelling, or use fewer words.', loosen: none && time !== 'Any time', kindNone: none && !!kind && time === 'Any time', toAll: () => this.seek2(q),
      fixed: any && !!fix && !none, real, asked: q, asIs: () => this.setState({ asIs: true }),
      isSum: !!quickly && !!quickly.sum, sumAsk: quickly ? quickly.ask : '', sumBig: quickly ? quickly.big : '', sumUnit: quickly ? quickly.unit || '' : '', copySum: () => { if (typeof navigator !== 'undefined' && navigator.clipboard) navigator.clipboard.writeText(quickly.big).catch(() => {}); this.setState({ copied: true }); }, copyWord: st.copied ? 'Copied' : 'Copy', bigSize: tight ? '44px' : '64px', bigLine: tight ? '50px' : '70px',
      isSky: !!quickly && !!quickly.sky, place: quickly ? quickly.place : '', curve, area: curve + ' V120 H20Z', skyBox: '0 0 ' + main + ' 120', skyW: main, hours: HOURS.map((h, i) => ({ t: h[1] + '°', h: (h[0] < 10 ? '0' : '') + h[0] + ':00', now: i === 3, x: nap[i][0], y: nap[i][1], ink: i === 3 ? 'var(--ink)' : 'var(--dim)' })), nowX: nap[3][0], nowY: nap[3][1], days: [['Tomorrow', '8° to 13°', 'Dry'], ['Wednesday', '6° to 10°', 'Showers'], ['Thursday', '3° to 8°', 'Clear']].map((x) => ({ d: x[0], t: x[1], s: x[2] })),
      isAll: any && !kind && !none, near, spots: near ? SPOTS.map((s) => ({ name: s[0], what: s[1], star: s[2], open: s[3], where: s[4], far: s[5], ic: icon(s[6]), tint: tile(s[7]), ink: HUES[s[7]][d] })) : [],
      head: near ? [] : faces.slice(0, 2), rest: near ? faces.slice(0, 5) : faces.slice(2, st.more2 ? 99 : 7), canMore: !near && !st.more2 && faces.length > 7, addMore: () => this.setState({ more2: true }),
      art: !!know && !quickly && !!strip, strip: strip ? strip.row.map((r) => picture(r.x, r.i, r.w, strip.h)) : [], toImages: () => this.seek2(real, 'images'),
      know: !!know && wide, knowIn: !!know && !wide, kn: know ? { src: pic(know.art), name: know.name, kind: know.kind, text: know.text, facts: know.facts.map((f) => ({ a: f[0], b: f[1] })), from: this.spot(know.from).name, run: () => open(know.from) } : { facts: [] }, artH: Math.round(side * .68) + 'px',
      asks: know ? know.asks.map((a, i) => ({ t: a[0], a: a[1], from: this.spot(a[2]).name, open: st.ask === i, shut: st.ask !== i, x: st.ask === i ? 'true' : 'false', turn: st.ask === i ? 'rotate(180deg)' : 'none', run: () => this.setState({ ask: st.ask === i ? -1 : i }), go: () => open(a[2]) })) : [],
      isImages: any && kind === 'images' && !none, gridW: gridW + 'px', lines: any && kind === 'images' && arts.length ? this.rowsOf(arts, gridW, tall, 12).map((r) => ({ cells: r.row.map((c) => picture(c.x, c.i, c.w, r.h)) })) : [],
      shot: !!shot, shotSide: !!shot && w >= 900, shotOver: !!shot && w < 900, sh: shot ? { src: pic(shot[0]), alt: shot[1], host: shot[2], ratio: String(shot[3]), h: Math.round((w >= 900 ? 340 : box) / shot[3]) + 'px', run: () => open(shot[4]), shut: () => this.setState({ shot: -1 }), prev: () => this.setState({ shot: (st.shot + arts.length - 1) % arts.length }), next: () => this.setState({ shot: (st.shot + 1) % arts.length }), keep: () => this.save(shot[0] + '.jpg', '1 MB') } : {},
      isVideos: any && kind === 'videos' && !none, cards: any && kind === 'videos' ? FILMS.map((f) => { const n = tight ? 1 : w < 900 ? 2 : 3, cw = Math.floor((box - 24 * (n - 1)) / n); return { src: pic(f[0]), t: f[1], by: f[2], len: f[3], when: f[4], w: cw + 'px', h: Math.round(cw * 9 / 16) + 'px', run: () => open(f[5]) }; }) : [],
      isNews: any && kind === 'news' && !none, top: { src: pic(STORIES[0][0]), h: Math.round(main * .46) + 'px' }, news: any && kind === 'news' ? STORIES.map((s) => ({ src: pic(s[0]), t: s[1], d: s[2], by: s[3], when: s[4] < 24 ? s[4] + ' hours ago' : s[4] < 48 ? 'Yesterday' : Math.floor(s[4] / 24) + ' days ago', run: () => open(s[5]) })).map((s, i) => Object.assign(s, { first: i === 0, later: i > 0 })) : [], headSize: tight ? '22px' : '28px', headLine: tight ? '28px' : '34px',
      foot: any && !none && !isAi && !(quickly && quickly.sum)
    };
  },
  steer(k, e, act) { // the arrows walk the results, Enter opens one, and / starts a new search
    const st = this.state, id = this.at(this.cur()), tag = e.target && e.target.tagName;
    if (id[0] !== 's' || st.panel || st.finding || st.loading || tag === 'INPUT') return;
    if (k === '/') { act(() => this.results(id, 1, st.w, true).wake()); return; }
    const r = this.results(id, 1, st.w, true), n = r.isAll ? r.head.length + r.rest.length : 0; if (!n) return;
    const list = r.head.concat(r.rest);
    if (k === 'arrowdown' || k === 'arrowup') act(() => { this.setState({ mark: clamp(st.mark + (k === 'arrowdown' ? 1 : -1), 0, n - 1) }); this.later(() => { const p = this.pageEl, m = p && p.querySelector && p.querySelector('[data-hit="true"]'); if (m && m.scrollIntoView) m.scrollIntoView({ block: 'nearest' }); }, 0); });
    else if (k === 'enter' && st.mark >= 0 && list[st.mark] && tag !== 'BUTTON') act(() => list[st.mark].run(e));
  },
  siftVals() {
    const st = this.state, tight = st.w < 700, on = !!this.opt('snew'), pickOne = (t, key, opts) => ({ t, opts: opts.map((o) => this.seg(o, this.opt(key) === o, () => this.write(key, o))) });
    return { isSift: st.panel === 'sift', siftX: st.x + 'px', siftY: ((tight ? 182 : 210) + (this.opt('bar') ? 34 : 0)) + 'px', sift: [pickOne('Time', 'stime', ['Any time'].concat(Object.keys(RANGES))), pickOne('Region', 'splace', ['Everywhere', 'United Kingdom']), pickOne('Safe search', 'ssafe', ['Off', 'Moderate', 'Strict'])], siftNew: { on: on ? 'true' : 'false', run: () => this.write('snew', !on), track: on ? 'var(--ink)' : 'var(--off)', knob: on ? 'var(--base)' : 'var(--pop)', knobAt: on ? 'flex-end' : 'flex-start' } };
  }
};
