# Security

## Report a problem

Please **do not open a public issue** for a security problem. Use GitHub's [private report](https://github.com/sakramentas/supernova/security/advisories/new) instead. Tell us the version, what you did, what happened, and what somebody could do with it. This is a project of volunteers: we answer as soon as we can, and give you credit in the release notes if you want it.

Only the newest version gets fixes.

## What we protect

A browser runs programs of strangers. This one does so in a car, on a system that no longer gets updates from its maker. So these are the promises that a report can be about:

| Promise | Where it is kept |
|---|---|
| A page cannot touch the unit's files, other apps or the car | the engine can only call the functions of `src/abi/engine_api.h` |
| A page cannot read another site's cookies or use another site's login | `src/host`, cookies: a site gets its cookies only from its own pages |
| Connections are encrypted and checked | TLS 1.2 with BearSSL, against the certificates in the package; only https |
| A page cannot freeze the app or use up the memory | limits for time and memory in the engine. If a page brings it down all the same, only the engine starts anew |
| No moving pictures while driving | `src/host` asks the car before each film and while it plays |
| Installing a site app cannot replace other apps | only the numbers 0xF0 to 0xF7, and only free ones or our own |

## Known limits

- Cookies and storage lie **unencrypted** on the unit's disk. Whoever has the car's head unit has your logins. Sign out in **Settings** before you sell the car or leave it at a workshop.
- There is no protection between two pages of the *same* site, as in any browser, and no sandbox process around the engine. A mistake in the engine's C++ code is a mistake in the app.
- Certificates that were withdrawn before their end are not noticed.
- The packages of the store are checked by their SHA-256 sum, not signed.
