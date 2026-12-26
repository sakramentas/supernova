// SPDX-License-Identifier: MIT

/** HLS: a text file that lists the pieces of a video */
const PLAYLIST = /^(application|audio)\/(vnd\.apple\.mpegurl|x-mpegurl|mpegurl)$/;

const CONTAINER =
  /^(video|audio)\/(mp4|x-m4v|m4a|x-m4a|quicktime|mp2t|webm|ogg|mpeg|mp3|aac|aacp|x-matroska|wav|x-wav)$/;

/** How the names of the codecs begin that the decoder knows */
const CODEC = /^\s*(avc[13]|mp4a|mp3|vp0?[89]|opus|vorbis|aac)/;

/** video.canPlayType('video/mp4; codecs="avc1.4d401e"'): 'probably', 'maybe' or '' for no. */
export const canPlayType = type => {
  const [container, ...parameters] = String(type || '')
    .toLowerCase()
    .split(';');
  if (PLAYLIST.test(container.trim())) return 'maybe';
  if (!CONTAINER.test(container.trim())) return '';

  const codecs = /codecs\s*=\s*["']?([^"']*)/.exec(parameters.join(';'));
  if (!codecs) return 'maybe';
  return codecs[1].split(',').every(codec => CODEC.test(codec)) ? 'probably' : '';
};
