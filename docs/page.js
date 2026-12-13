const preview = document.querySelector('.preview');
const dialog = document.querySelector('dialog');
if (typeof dialog.showModal === 'function') {
  preview.addEventListener('click', event => {
    if (event.ctrlKey || event.shiftKey || event.metaKey || event.altKey) return;
    event.preventDefault();
    dialog.showModal();
  });
  dialog.querySelector('.close').addEventListener('click', () => dialog.close());
  dialog.addEventListener('click', event => {
    if (event.target === dialog) dialog.close();
  });
}

const search = document.querySelector('.search');
const input = search.querySelector('input');
const catalog = document.getElementById('catalog');
const groups = [...document.querySelectorAll('#groups > section')];
const summary = catalog.querySelector('summary');
const matches = document.getElementById('matches');
const note = catalog.querySelector('.note');
search.hidden = false;

function filterFormats() {
  const raw = input.value.trim().toLowerCase();
  const query = raw.includes('.') ? raw.slice(raw.lastIndexOf('.') + 1) : raw;
  let count = 0;
  const strong = groups.some(group => [...group.querySelectorAll('li')].some(item =>
    item.textContent === '.' + query || item.title.toLowerCase() === query));
  for (const group of groups) {
    let visible = 0;
    for (const item of group.querySelectorAll('li')) {
      const ext = item.textContent.slice(1);
      const name = item.title.toLowerCase();
      const full = ext === query || name === query;
      const partial = !strong && (name.includes(query) || ext.includes(query) ||
        group.querySelector('h3').textContent.toLowerCase().includes(query));
      item.hidden = !(full || partial);
      if (!item.hidden) visible++;
    }
    group.hidden = !visible;
    count += visible;
  }
  summary.hidden = Boolean(query);
  catalog.open = Boolean(query && count);
  note.hidden = Boolean(query && !count);
  matches.hidden = !query;
  matches.textContent = !query ? '' : count ? count === 1 ? '1 matching extension' :
    count + ' matching extensions' : 'No matching extension. Try another name or file extension.';
}
input.addEventListener('input', filterFormats);
if (input.value) filterFormats();

const copy = document.querySelector('.hash button');
const statusText = document.getElementById('copy-status');
if (navigator.clipboard?.writeText) {
  copy.hidden = false;
  copy.addEventListener('click', async () => {
    const value = document.getElementById('checksum').textContent.trim();
    try {
      await navigator.clipboard.writeText(value);
      statusText.textContent = 'Checksum copied';
    } catch {
      statusText.textContent = 'Select the checksum above to copy it manually.';
    }
  });
}
