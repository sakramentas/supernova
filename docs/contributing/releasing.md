# Releasing

A release is three things with one number: a tag and a page on GitHub for people who read, and a package in the store for cars. Only maintainers can publish one.

A push to `main` reaches no car. Cars read `spappstore.json` on `main`, and only a new entry there offers an update. The packages themselves live on the branch `store`, so that a clone of the source stays small.

```text
pull requests ──► "Release 0.8.0" ──► package on `store` ──► "Publish 0.8.0 for cars" ──► Release workflow
each with a line    version, date,      built from main         the list in main            tag, page and
in the changelog    notes                                       cars see it now             package on GitHub
```

## All the time

Everything comes to `main` by pull request, also from maintainers. If people will notice a change, its pull request adds a line under *Unreleased* in `CHANGELOG.md`. Then nobody has to remember later what happened.

## Which number

| | when | example |
|---|---|---|
| the last one | something was broken and works now | 0.7.0 → 0.7.1 |
| the middle one | something new | 0.7.1 → 0.8.0 |
| the first one | not before we trust it in cars | 1.0.0 |

## 1. The release pull request

Call it *Release 0.8.0*. It changes only this:

1. `src/host/version.h`: `SUPERNOVA_VERSION` for people, and `SUPERNOVA_VERSION_CODE`, a whole number that has to grow, for the store.
2. `CHANGELOG.md`: what was *Unreleased* gets the number, the date, and a line that says where the version has run: simulator, or which car. An empty *Unreleased* stays above it, and the links at the end get a new line.
3. The notes in `docs/releases`, a file for each version ([0.7.1](../releases/0.7.1.md) is an example): the few things that matter to somebody with a car, how to update, and what is not proven. It is the upper half of the page on GitHub, so links in it need whole addresses.

Before it is merged, all [simulator scenarios](testing.md#scenarios) pass with the package. Also try the update from the package that cars have now.

## 2. The package

```sh
make clean && make package        # build/supernova.zip
```

1. Copy it to the branch `store` as `packages/0x000000E3-VERSION.zip`, commit, push.
2. In a pull request, *Publish 0.8.0 for cars*, add an entry to `spappstore.json` with address, size and SHA-256 sum of the file. Move the entry before it into `versions`, so that people can go back.
   When the release is urgent and small, both pull requests may be one with two commits: the package is then built from the first of them.
3. Merge it, and check the list with the store's own tool, [`repo-tool.py check`](https://github.com/aaayd/SPAppstore).

## 3. The page on GitHub

On GitHub: [Actions → Release](https://github.com/sakramentas/supernova/actions/workflows/release.yml) → *Run workflow*, and type the version. It downloads the package that cars get, compares its sum with the list, puts the notes and the changelog together, tags the commit that offered the version to cars and publishes the page. If something does not fit together, it stops and says what. It does not matter if `main` has moved on in the meantime.

When one pull request brings several versions to the store, use a merge commit to keep the source history. The release tool looks up the exact package by its checksum. If it first arrived on the main branch under `versions`, the tool looks through that commit's ancestors for the matching app, package and version header. It stops if the matching source is missing.

To see the page before, run the same here:

```sh
python3 tools/build/release.py 0.8.0 out/release        # then read out/release/notes.md
```

## 4. In a car

Install it from the store in a car, if you have one, and add what you saw to the changelog.

## Never

- Never replace a published package. Its sum is in the lists; a new file needs a new version.
- Never change the number `0xE3`: it is how the unit knows the app.
- Never say "works in the car" of a version that has not run in one.
