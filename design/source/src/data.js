const SITES = {
  tide: { icon: 'waves', host: 'tidelines.example', path: '/harbour-time', title: 'How a harbour keeps time', kind: 'article', bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#636363', '#9C9C9C'], rule: ['#DADADA', '#333333'], paras: [
    'Every harbour runs on two clocks. One hangs in the station. The other is the water, and it loses about fifty minutes a day.',
    'The reason is the moon. The earth turns once in twenty-four hours, but the moon has moved on by then, so the same quay needs another fifty minutes to catch up with it. High water today at noon means high water tomorrow at ten to one.',
    'Twice a month the sun and moon pull along one line. Those are spring tides: the highest highs, the lowest lows, and the days when a boat can sit on the mud where it floated the week before. Between them come the neaps, when the water hardly bothers.',
    'Pilots once kept a single number for each port, called its establishment. It was the wait between the moon passing overhead and the tide arriving at the wall. With that number and an almanac, a stranger could enter the harbour at night.',
    'In the 1870s William Thomson built a machine of pulleys that added the pulls together and drew the curve on paper. A clerk turned a handle, and a year of tides came out in an afternoon.'] },
  north: { icon: 'mountain-snow', host: 'north.example', path: '/series/winter', title: 'Winter, 64° north', kind: 'photo', bg: ['#0D1826', '#0D1826'], ink: ['#F2F5F8', '#F2F5F8'], dark: true },
  kiln: { icon: 'amphora', host: 'kiln.example', path: '/shop', title: 'Stoneware, made to order', kind: 'shop', bg: ['#E3E8E9', '#E3E8E9'], ink: ['#1A2021', '#1A2021'], light: true },
  grid: { icon: 'grid-2x2', host: 'quietgrid.example', path: '/start', title: 'Grid in four rules', kind: 'note', bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#636363', '#9C9C9C'], rule: ['#DADADA', '#333333'], paras: [
    'Name the columns before you place anything in them. A grid with names reads like a sentence, and a sentence is easier to fix than a sum.',
    'Let the content set the rows. Fixed heights look tidy until the first long word arrives.',
    'Put the gap on the grid and nowhere else. Margins between children are where layouts go to drift.',
    'When two things must line up, give them the same parent. If they cannot share one, use subgrid.'] },
  rye: { icon: 'wheat', host: 'bakersclock.example', path: '/rye', title: 'Rye, day two', kind: 'note', bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#636363', '#9C9C9C'], rule: ['#DADADA', '#333333'], paras: [
    'The starter should smell of apples now, not of paint. If it smells of paint, feed it and wait until evening.',
    'Mix the dough wet. Rye has little gluten to build, so there is nothing to knead. A spoon is enough.',
    'Fill the tin halfway, smooth the top with a damp hand and leave it alone. When the first cracks open, light the oven.'] },
  wave: { icon: 'radio', host: 'longwave.example', path: '/night', title: 'The night programme', kind: 'note', bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#636363', '#9C9C9C'], rule: ['#DADADA', '#333333'], paras: [
    'Long wave bends with the ground, so one tall mast can reach a ship that is well past the horizon.',
    'After dark the band fills up. Stations that were silent at tea arrive by midnight, some of them from another country.',
    'Turn the set, not the dial. The aerial is inside, and it has a direction.'] },
  ferry: { icon: 'ship', host: 'ferry.example', path: '/crossing', title: 'Before you cross', kind: 'note', bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#636363', '#9C9C9C'], rule: ['#DADADA', '#333333'], paras: [
    'Foot passengers board first, from the lower gate. Cars wait until the ramp lights turn white.',
    'Crossings are held when the wind passes force eight. The board on the quay is always ahead of the website.',
    'Bicycles go on the port side, wheels in the rail.'] },
  maps: { icon: 'map', host: 'oldmaps.example', path: '/1890', title: 'Survey sheets, 1890', kind: 'plain', http: true, bg: ['#FFFFFF', '#FFFFFF'], ink: ['#111111', '#111111'], light: true },
  film: { icon: 'film', host: 'slowboat.example', path: '/north', title: 'North by night boat', kind: 'video', bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#636363', '#9C9C9C'] }
};
const POTS = [
  { name: 'Jug, 1.2 litres', fill: '#5B6B70', glaze: '#2F4A54', d: 'M62 30 H112 C112 60 132 80 132 122 C132 164 118 200 87 200 C56 200 42 164 42 122 C42 80 62 60 62 30Z M112 48 C160 44 168 112 128 132 L126 118 C150 104 146 60 114 62Z', g: 'M62 30 H112 C112 60 132 80 132 116 C104 128 70 104 42 118 C44 80 62 60 62 30Z' },
  { name: 'Wide bowl', fill: '#8A8F88', glaze: '#D9DED6', d: 'M8 118 H172 C168 168 132 192 112 194 V200 H68 V194 C48 192 12 168 8 118Z', g: 'M8 118 H172 C171 132 167 143 162 152 C120 140 66 158 18 150 C12 141 9 130 8 118Z' },
  { name: 'Bottle', fill: '#3C4244', glaze: '#8B2F4B', d: 'M80 14 H100 V66 C100 84 126 92 126 122 V186 C126 194 120 200 112 200 H68 C60 200 54 194 54 186 V122 C54 92 80 84 80 66Z', g: 'M80 14 H100 V66 C100 84 126 92 126 122 V134 C102 126 78 144 54 132 V122 C54 92 80 84 80 66Z' },
  { name: 'Mug', fill: '#A3705A', glaze: '#E9ECE8', d: 'M46 106 H118 V186 C118 194 112 200 104 200 H60 C52 200 46 194 46 186Z M118 122 C156 118 156 176 118 174 V162 C140 164 140 132 118 134Z', g: 'M46 106 H118 V152 C96 160 70 144 46 154Z' },
  { name: 'Lidded jar', fill: '#6F7F6A', glaze: '#3E5240', d: 'M82 62 H98 V76 C120 78 134 86 136 98 H44 C46 86 60 78 82 76Z M40 102 H140 C146 150 134 200 118 200 H62 C46 200 34 150 40 102Z', g: 'M40 102 H140 C142 120 142 136 139 150 C106 140 76 162 41 148 C38 134 38 118 40 102Z' },
  { name: 'Low plate', fill: '#4C5A6B', glaze: '#9FB2C4', d: 'M4 168 H176 C170 186 138 194 120 194 V200 H60 V194 C42 194 10 186 4 168Z', g: 'M4 168 H176 C175 172 172 176 169 179 C120 174 66 184 12 179 C8 176 5 172 4 168Z' }
];
