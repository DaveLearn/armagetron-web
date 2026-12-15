# armagetron-web

[Armagetron Advanced](https://www.armagetronad.org/) 0.2.9.3.1 in a browser tab,
with peer-to-peer multiplayer: one player hosts, everyone else opens the invite
link. There is no game server to run.

**Play:** <https://davelearn.github.io/armagetron-web/> (part of
[Netfest](https://davelearn.github.io/netfest/))

## Build

You need [pixi](https://pixi.sh); it fetches everything else.

```bash
git clone --recurse-submodules https://github.com/DaveLearn/armagetron-web
cd armagetron-web
pixi run setup-emsdk   # once, about 1.5 GB
pixi run build         # client and server
pixi run serve         # http://localhost:8090
```

`pixi run publish-site` builds the site and pushes it to the `gh-pages` branch.

## How it works

| Where | What |
|---|---|
| `engine/` | Upstream's source with small changes, all behind `__EMSCRIPTEN__` (branch `web`) |
| `port/sdl_web.cpp` | The parts of SDL 1.2 the game uses, on browser APIs: window, keyboard, sound, images |
| `port/gl1.cpp` | The fixed-function OpenGL 1.x it draws with, on WebGL 2 |
| `port/net_web.cpp` | Packets and waiting, in place of UDP sockets |
| `web/index.html` | Menu, host settings, starting the game |
| `web/netplay.js` | Invite links, WebRTC and packet routing. Not specific to this game |
| `web/server-worker.js` | Runs the dedicated server in a Web Worker on the host's page |
| `web/stage.py` | Puts the site together in `build/site` |

The game's menus and rounds are nested loops that wait in the middle, so it's
built with Asyncify: every wait hands control back to the browser.

Maps that a server would normally download from the internet aren't available;
the ones that come with the game are.

## Licence

Armagetron Advanced is under the GNU GPL, version 2 or later, and so is this
port (`licenses/GPL-2.0.txt`). See `web/SOURCE.md` for the libraries included.
