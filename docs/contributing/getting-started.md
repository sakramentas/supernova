# Getting started

At the end of this page you will have changed Supernova and seen the change. You do not need a car.

## 1. What you need

A computer with Linux on x86-64 (a virtual machine or WSL is fine) and about 3 GB of free space.

On Ubuntu 24.04:

```sh
sudo apt install clang clang-format lld llvm make git curl unzip pkg-config python3-venv
```

and [Node.js](https://nodejs.org) 22 or newer.

## 2. Build

```sh
git clone https://github.com/sakramentas/supernova
cd supernova
make setup      # downloads compilers and libraries in fixed versions into deps/
make desktop    # builds the engine for your computer
```

`make help` lists everything else.

## 3. Look at a page

```sh
build/desktop/supernova build/stage app://local/home.html wait:500 shot:out/home.png
```

This opens the home page, waits half a second and saves a picture. The program has no window: you tell it what to do in steps, which makes it easy to repeat something exactly. A few of them:

| Step | Does |
|---|---|
| `wait:500` | lets the page live for 500 ms |
| `tap:300,400` | touches the screen there |
| `drag:300,700,300,200` | scrolls |
| `type:hello` | types on the on-screen keyboard |
| `shot:out/a.png` | saves what the screen shows |

[The desktop program](desktop-program.md) has all steps and options. It opens real sites as well: put `https://…` in place of `app://…`.

## 4. Change something

Open `src/pages/home/start-view.js`, change the text `Quick access`, and run

```sh
make desktop && build/desktop/supernova build/stage app://local/home.html wait:500 shot:out/home.png
```

again. That is the whole loop.

## 5. Find your way

| You want to change | Look in |
|---|---|
| Supernova's own pages | `src/pages` |
| toolbar, keyboard, navigation bar | `src/engine/ui` |
| how a page looks | `src/engine/render`, `src/engine/css` |
| what scripts can do | `src/runtime` |
| network, files, installing apps | `src/host` |

## 6. Check it

```sh
make format     # spaces and line breaks
make lint       # common mistakes
make test       # all tests, a few minutes
```

Then open a pull request: [CONTRIBUTING.md](../../CONTRIBUTING.md) says how.

## 7. The program of the head unit

```sh
make package                                   # build/supernova.zip
tools/simulator/run.sh build/supernova.zip     # runs it in the simulator
```

You need this only when you change `src/host`, `src/platform` or something that depends on the ARM processor. [Testing](testing.md#the-simulator) explains the simulator.

## If something fails

- `make setup` stops: a download was cut off. Run it again; it goes on where it was.
- Odd errors after switching branches: `make clean`, then build again. The libraries stay built.
- Anything else: open an issue with the last twenty lines. If this page was wrong, that is a mistake, too, and we want to know.
