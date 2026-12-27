# Contributing to Supernova

Thank you for being here. This page is the short way in; the details are one link further.

## Ways to help

| You have | You can |
|---|---|
| a car with a Sensus head unit | [report what works and what does not](https://github.com/sakramentas/supernova/issues/new?template=car-report.yml), with photos |
| a site that looks wrong | [report the site](https://github.com/sakramentas/supernova/issues/new?template=site-report.yml) |
| some JavaScript or CSS | improve the built-in pages (`src/pages`) or add a missing web API (`src/runtime`) |
| some C or C++ | make the engine faster, or teach it another piece of CSS (`src/engine`) |
| an eye for words or design | improve a text, a screen, a document |

Look for the labels [`good first issue`](https://github.com/sakramentas/supernova/labels/good%20first%20issue) and [`help wanted`](https://github.com/sakramentas/supernova/labels/help%20wanted).

## The first hour

1. [Getting started](docs/contributing/getting-started.md): build it and see your first change on the screen.
2. [Architecture overview](docs/architecture/overview.md): where things live and why.
3. [Code style](docs/contributing/code-style.md): how our code reads.

## From an idea to a merge

1. **Talk first about big things.** For a new feature or a change across several folders, open an issue before you write the code. A typo or a clear bug needs no issue.
2. **Make a branch** in your fork, and keep one subject per pull request. Small ones are reviewed sooner.
3. **Add a test** that fails without your change. [Testing](docs/contributing/testing.md) shows where it goes. If something can only be seen in a car, say so in the pull request.
4. **Run `make format lint test`.** The same checks run on GitHub.
5. **Say it in the changelog**, under *Unreleased* in `CHANGELOG.md`, if people will notice the change.
6. **Open the pull request** and fill in the template. Pictures say more than words when a screen changes.
7. **A maintainer reviews it.** We look at three things: does it work, will the next person understand it, can it harm a car or its owner. Questions in a review are questions, not a verdict.

Commit messages: a first line in the imperative that says what the commit does (`Keep cookies of a site app when it is updated`), then, if it is not obvious, why.

## Three rules that are not about style

**The car comes first.** Nothing in Supernova may start with the car, run in the background after the app is closed, change files of the unit or of other apps, or show a moving picture while driving. A change that loosens one of these needs a very good reason and a discussion.

**Say what is proven.** "Works in the simulator" and "works in a car" are different sentences. Write the one that is true.

**Only code that we may use.** Everything you add must be yours or under a licence that fits MIT. Some projects of the Sensus community are under the GPL or forbid commercial use: reading them for facts is fine, copying their code into Supernova is not. New libraries need an entry in `third_party/LICENSES.txt`.

By contributing you agree that your work is published under the [MIT licence](LICENSE) of the project.

## Questions

Ask in an [issue](https://github.com/sakramentas/supernova/issues). There are no silly questions about a computer that nobody has documented.
