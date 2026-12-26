# Releasing

A release is a version in this repository and a package that cars can install. Only maintainers can publish one.

A push to `main` reaches no car. Cars read `spappstore.json` on `main`, and only a new entry there offers an update. The packages themselves live on the branch `store`, so that a clone of the source stays small.

## Before

1. All checks on `main` are green.
2. The version is raised in `src/host/version.h`: `SUPERNOVA_VERSION` for people, and `SUPERNOVA_VERSION_CODE`, a whole number that has to grow, for the store.
3. `CHANGELOG.md` has the version, its date, and says where it has run: simulator, or which car.
4. All [simulator scenarios](testing.md#scenarios) pass with the package. Also try the update from the package that cars have now.

## Make the package

```sh
make clean && make package        # build/supernova.zip
```

## Publish it

1. Copy the package to the branch `store` as `packages/0x000000E3-VERSION.zip`, commit, push.
2. Add an entry to `spappstore.json` with address, size and SHA-256 sum of the file. Move the entry before it into `versions`, so that people can go back.
3. Check the list with the store's own tool, [`repo-tool.py check`](https://github.com/aaayd/SPAppstore).
4. Merge that change to `main`, tag the commit `v0.6.0`, and make a GitHub release with the text of the changelog.
5. Install it from the store in a car, if you have one, and add what you saw to the changelog.

## Never

- Never replace a published package. Its sum is in the lists; a new file needs a new version.
- Never change the number `0xE3`: it is how the unit knows the app.
- Never say "works in the car" of a version that has not run in one.
