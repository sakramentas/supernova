// SPDX-License-Identifier: MIT
//
// The lists that the built-in pages keep. All are arrays of { url, title }.
const list = (key, initial = []) => ({
  all() {
    const saved = localStorage.getItem(key);
    // the first versions kept plain addresses
    return saved
      ? JSON.parse(saved).map(site => (typeof site === 'string' ? { url: site } : site))
      : initial;
  },
  save(sites) {
    localStorage.setItem(key, JSON.stringify(sites));
  },
  has(url) {
    return this.all().some(site => site.url === url);
  },
  add(site) {
    this.save([site, ...this.all().filter(other => other.url !== site.url)]);
  },
  append(site) {
    this.save([...this.all().filter(other => other.url !== site.url), site]);
  },
  remove(url) {
    this.save(this.all().filter(site => site.url !== url));
  },
  moveUp(url) {
    const sites = this.all();
    const index = sites.findIndex(site => site.url === url);
    if (index < 1) return;
    [sites[index - 1], sites[index]] = [sites[index], sites[index - 1]];
    this.save(sites);
  },
});

// 'kept' is the name from the time before Supernova. It stays, so that nobody loses the list.
export const favorites = list('kept');

export const quickAccess = list('quick-access', [
  { url: 'https://www.youtube.com/', title: 'YouTube', icon: 'youtube' },
  { url: 'https://www.netflix.com/', title: 'Netflix', icon: 'netflix' },
  { url: 'app://local/home.html#tv', title: 'TV / IPTV', icon: 'screen' },
]);

export const videos = list('videos');
export const channelLists = list('channel-lists');
