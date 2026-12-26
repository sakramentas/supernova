# Decisions

Why some things are as they are. When you change one of them, change this page, too. New entries go to the end.

### 1. Small libraries, not a port of WebKit

A port of an old WebKit or of Cobalt would show more sites. It would also be tens of megabytes, need years of patches for this system, and nobody could change it in an evening. Small libraries gave a first page in days. The price: we write many web APIs ourselves, and some sites break.

### 2. The engine is a Linux program

Visual Studio 2008 cannot compile modern C++. Clang can make code for ARM, but not for the libraries of Windows CE. A static Linux program needs of its system only some calls, and we answer them (`src/platform/syscalls.c`).

### 3. The DOM is in JavaScript, the layout in C++

The scripts change the DOM all the time, so it lives where they do, and no call has to cross the border. The price is step 6 of [the life of a page](overview.md#the-life-of-a-page): the tree is written as HTML and read again.

### 4. The interface around the page is not HTML

The first version drew the keyboard as a part of the page. Each key took a third of a second in the car. Now `src/engine/ui` paints it directly, one key at a time.

### 5. A copy of the engine in each site app

One engine for all would save space. But the unit starts each app from its own folder, an update of the browser could break all site apps at once, and the unit's installer deletes what belongs to an app with it. Copies are simple and safe. We may come back to this.

### 6. The FFmpeg we ship is small and separate

Only the decoders and formats that we use, no part under the GPL, and in a program of its own that is joined to ours at the end of the build. So a page cannot stop a film, and anybody can replace FFmpeg, as its licence wants.

### 7. DRM and driving

We do not work around copy protection. And we do not show moving pictures while the car drives; if the unit does not say whether it does, we ask the person.

### 8. The name of the program file is `web.exe`

It is from the first version. Installed site apps and the update from Sensus Web depend on it.

### 9. The app shows only what it is

A site app that has hidden its toolbar shows it again when it leaves its own site. Nobody should type a password without seeing where.
