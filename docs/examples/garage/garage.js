// SPDX-License-Identifier: MIT
// In a real app, a tap would send something:  fetch('/api/door', { method: 'POST' })
const icon = path =>
  `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">${path}</svg>`;

const TILES = [
  {
    name: 'Garage door',
    states: ['closed', 'open'],
    icon: icon('<path d="M3 21V9l9-6 9 6v12M7 21v-8h10v8M7 17h10"/>'),
  },
  {
    name: 'Lights',
    states: ['off', 'on in the yard'],
    isOn: true,
    icon: icon('<path d="M9 18h6M10 21h4M12 3a6 6 0 0 0-3 11v1h6v-1a6 6 0 0 0-3-11z"/>'),
  },
  {
    name: 'Heating',
    states: ['19 degrees', '21 degrees'],
    icon: icon('<path d="M12 3c3 4 5 6 5 10a5 5 0 0 1-10 0c0-2 1-3 2-4 1 2 2 2 3-6z"/>'),
  },
  {
    name: 'Alarm',
    states: ['off', 'on'],
    icon: icon('<path d="M12 3l8 3v6c0 5-4 8-8 9-4-1-8-4-8-9V6z"/>'),
  },
];

const tiles = document.getElementById('tiles');
for (const tile of TILES) {
  const element = document.createElement('div');
  const show = () => {
    element.className = tile.isOn ? 'tile on' : 'tile';
    element.innerHTML = `${tile.icon}<div><b>${tile.name}</b><span>${tile.states[tile.isOn ? 1 : 0]}</span></div>`;
  };
  element.addEventListener('click', () => {
    tile.isOn = !tile.isOn;
    show();
  });
  show();
  tiles.append(element);
}

const showTime = () => {
  const now = new Date();
  document.getElementById('clock').textContent = now.toLocaleTimeString('en-GB', {
    hour: '2-digit',
    minute: '2-digit',
  });
  document.getElementById('date').textContent = now.toLocaleDateString('en-GB', {
    weekday: 'long',
    day: 'numeric',
    month: 'long',
  });
};
showTime();
setInterval(showTime, 1000);
