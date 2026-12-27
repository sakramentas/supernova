// SPDX-License-Identifier: MIT
//
// The player page (media.html): plays the address, or shows it as a list of channels.
const $ = id => document.getElementById(id);

const MAX_ROWS = 80; // more would make the page slow; the search field finds the rest
const ROWS_WITHOUT_SEARCH = 12;

const address = location.href;
const path = address.replace(/[?#].*/, '');
// a % that begins no escape stands for itself
const fileName = decodeURIComponent(
  (path.split('/').pop() || '').replace(/%(?![0-9a-f]{2})/gi, '%25'),
);

/* ---- the player ---- */

const errorTexts = {
  [MediaError.MEDIA_ERR_NETWORK]:
    'It did not arrive: the address did not answer or the connection was lost.',
  [MediaError.MEDIA_ERR_DECODE]: 'The file is damaged.',
  [MediaError.MEDIA_ERR_SRC_NOT_SUPPORTED]:
    'This kind of video does not play here. Protected films, such as those of Netflix, play only on licensed devices.',
};

const explain = (error, url) => {
  const { protocol, port } = new URL(url);
  const usedPort = port || (protocol === 'http:' ? '80' : '443');
  if (error?.code === MediaError.MEDIA_ERR_NETWORK && usedPort !== '443')
    return `This address uses port ${usedPort}. The car lets only port 443 (https) out, so it does not open here.`;
  return errorTexts[error?.code] || 'It did not play.';
};

let player = null;

const play = (url, title) => {
  const kind = /\.(mp3|aac|m4a|ogg|opus)$/i.test(url.replace(/[?#].*/, '')) ? 'audio' : 'video';
  $('complaint').textContent = '';
  if (player?.localName !== kind) {
    player = document.createElement(kind);
    player.setAttribute('controls', '');
    player.setAttribute('preload', 'none');
    player.addEventListener('error', () => {
      $('complaint').textContent = explain(player.error, player.src);
    });
    $('player').replaceChildren(player);
  }
  player.src = url;
  $('title').textContent = document.title = title;
  player.play().catch(() => {}); // the error event says why
};

/* ---- lists of channels ---- */

// Reads an M3U list: #EXTINF:-1 group-title="News",Name of the channel, then its address.
const parseChannels = text => {
  const channels = [];
  let name = '';
  let group = '';
  for (const line of text.split(/\r?\n/).map(line => line.trim())) {
    if (line.startsWith('#EXTINF')) {
      name = line.replace(/^#EXTINF:[^,"]*("[^"]*"[^,"]*)*,?/, '').trim();
      group = /group-title="([^"]*)"/.exec(line)?.[1] || '';
    } else if (line && !line.startsWith('#')) {
      if (URL.canParse(line, address)) {
        const url = new URL(line, address).href;
        channels.push({ name: name || line.split('/').pop(), group, url });
      }
      name = group = '';
    }
  }
  return channels;
};

const showChannels = channels => {
  const rows = document.createElement('div');
  let playing = '';

  const row = channel => {
    const node = document.createElement('div');
    node.className = channel.url === playing ? 'channel playing' : 'channel';
    node.innerHTML = '<div class="name"></div><div class="group"></div>';
    node.firstChild.textContent = channel.name;
    node.lastChild.textContent = channel.group;
    node.onclick = () => {
      playing = channel.url;
      play(channel.url, channel.name);
      showRows();
      scrollTo(0, 0);
    };
    return node;
  };

  const showRows = () => {
    const wanted = $('search')?.value.trim().toLowerCase() || '';
    const found = channels.filter(({ name, group }) =>
      `${name} ${group}`.toLowerCase().includes(wanted),
    );
    rows.replaceChildren(...found.slice(0, MAX_ROWS).map(row));
    if (found.length > MAX_ROWS) {
      const more = document.createElement('div');
      more.id = 'more';
      more.className = 'muted';
      more.textContent = `and ${found.length - MAX_ROWS} more: type a part of the name to find them`;
      rows.append(more);
    }
  };

  $('title').textContent = document.title = fileName;
  $('source').textContent = `${channels.length} channels. Tap one to watch it.`;
  if (channels.length > ROWS_WITHOUT_SEARCH) {
    const search = document.createElement('input');
    search.id = 'search';
    search.placeholder = 'Find a channel';
    search.addEventListener('input', showRows);
    $('channels').append(search);
  }
  $('channels').append(rows);
  showRows();
};

/* ---- start ---- */

const openList = async () => {
  try {
    const response = await fetch(address);
    if (!response.ok) throw new Error(`answer ${response.status}`);
    const text = await response.text();
    // The same file name ending is used for one HLS stream and for a list of channels. Such a list
    // may have #EXT-X- lines, too, but never these.
    const isStream = /^#EXT-X-(TARGETDURATION|STREAM-INF)/m.test(text);
    if (isStream) play(address, fileName);
    else showChannels(parseChannels(text));
  } catch (error) {
    $('complaint').textContent = `The list did not arrive: ${error.message}`;
  }
};

$('title').textContent = document.title = fileName;
$('source').textContent = location.host;
if (/\.m3u8?$/i.test(path)) openList();
else play(address, fileName);
