// SPDX-License-Identifier: MIT
//
// Collects what a site says about itself: names, theme colour, icons.
//
// The page that was open when the star was tapped has already told most of it. When only an
// address is known, the site is asked.

const readHead = (html, url) => {
  const page = new DOMParser().parseFromString(html, 'text/html');
  const meta = name =>
    page.querySelector(`meta[name="${name}"],meta[property="${name}"]`)?.getAttribute('content') ||
    '';
  const links = [...page.querySelectorAll('link[rel][href]')].map(link => ({
    rel: link.getAttribute('rel').toLowerCase(),
    href: new URL(link.getAttribute('href'), url).href,
    sizes: link.getAttribute('sizes') || '',
  }));
  return {
    title: page.querySelector('title')?.textContent || '',
    names: [meta('apple-mobile-web-app-title'), meta('application-name'), meta('og:site_name')],
    colour: meta('theme-color'),
    icons: links
      .filter(({ rel }) => /(^|\s)(icon|apple-touch-icon\S*)(\s|$)/.test(rel))
      .map(({ rel, href, sizes }) => ({ src: href, sizes, apple: rel.includes('apple') })),
    manifest: links.find(({ rel }) => rel === 'manifest')?.href || '',
  };
};

export const askSite = async url => readHead(await (await fetch(url)).text(), url);

export const askManifest = async url => {
  const manifest = await (await fetch(url)).json();
  return {
    names: [manifest.short_name, manifest.name].filter(Boolean),
    colour: manifest.theme_color || '',
    icons: (manifest.icons || [])
      .filter(icon => icon.src && icon.purpose !== 'monochrome')
      .map(icon => ({
        src: new URL(icon.src, url).href,
        sizes: icon.sizes || '',
        maskable: /maskable/.test(icon.purpose || ''),
      })),
  };
};
