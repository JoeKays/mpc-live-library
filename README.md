# Live Library

What the script API of the MPC does not offer, for controller scripts: outputs, inputs and Send To, insert effects, plugins with their parameters and displays, meters and notes, the
clip matrix with its rows and settings, the Q-Link mode and LEARN, and files, which the Lua of the MPC cannot read or write. No network, no window. It does nothing until a script asks.

> **It uses undocumented parts of the MPC software.** Each function of the MPC is compared with the code we know before it is called. On an MPC
> OS that does not fit you get `nil` or status 0 instead of a guess. The offsets of the data cannot be checked that way. Tested on an
> MPC Live III with 3.11.0.12, the code is the same in 3.10.0.49 and 3.10.1.12. Save your project before you try something new.

> **With another firmware it will probably not work.** It is made for MPC OS 3.10 and 3.11. After an update of the MPC most functions may
> do nothing until there is a new version of the library; only the ones for files do not depend on it.

## Works together with

This is one of eight projects for the MPC. Take only what you need, they find each other. All are in the [Open MPC catalog](https://open-mpc.github.io/).

| Project | What it does | Needs |
| --- | --- | --- |
| [Live Track Recorder](https://github.com/JoeKays/mpc-live-track-recorder) | an insert that records tracks live, one file each | - |
| [Live Output Recorder](https://github.com/JoeKays/mpc-live-output-recorder) | records the outputs live, and gives mixer and E16 their meters | - |
| [Live Web Mixer](https://github.com/JoeKays/mpc-live-web-mixer) | mixer and clips of the MPC in a browser | Live Library, Live Web Server |
| [Live Web Plugins](https://github.com/JoeKays/mpc-live-web-plugins) | the plugins of the MPC in a browser | Live Library, Live Web Server |
| [OXI E16 for MPC](https://github.com/JoeKays/mpc-oxi-e16) | the OXI E16 as a controller for mixer and Q-Links | Live Library |
| [Live Web E16](https://github.com/JoeKays/mpc-live-web-e16) | the layout editor for the OXI E16, in a browser | Live Web Server |
| **Live Library** (this one) | what the script API of the MPC does not offer, for scripts | - |
| [Live Web Server](https://github.com/JoeKays/mpc-live-web-server) | one web server for the pages of all of them | - |

## Use it

Two files: `live-library.so`, installed once for all scripts, and `live-library.lua`, which goes into yours. The MPC loads one signed script and has no `require`, so
the closure from `live-library.lua` is copied into yours ([`embed-libs.py`](https://github.com/JoeKays/mpc-oxi-e16/blob/main/tools/embed-libs.py) is an example of a script that does it):

```lua
local livelib = (function() ... end)()

local ok, why = livelib.open()                 -- false: not installed, or another version
if ok then
  local rows = livelib.scan()                  -- nil while it looks for the tracks, so ask again from the timer
  if rows then
    local key, route = livelib.track(0)        -- "hash:hash" of the name, output | input + 1 << 16 | monitor + 1 << 24
    local status, m = livelib.meters({ 0 })    -- m[1] = { left, right, velocity }, 1.0 = 0 dB
    local status, i = livelib.inputMeters({ 0 })   -- i[1] = { left, right, the highest since the last reset: left, right } of an audio track
    livelib.resetInput(0, key)                 -- forgets the highest level, as a tap on it on the MPC
    livelib.setRoute("output", 0, key, 9)      -- to output 1/2
    local p = livelib.plugin(0, key, 0)        -- the instrument of the track, 1-4 = insert effect; p.name, p.count
    if p then livelib.setParam(p, 0, 0.5) end  -- its first parameter, values are 0 to 1
    -- livelib.paramTextAt(p, 0, 0.5) -> the text it would have at 0.5, for menus; nothing is set
    -- livelib.presets(p) -> how many, the one that is chosen; livelib.presetName(p, n), livelib.setPreset(p, n)
    -- livelib.touchParam(p, 0, true) before and false after: as a finger on the knob, so the MPC can record automation
    -- livelib.openInsert(0, 1, key) opens the window of the second insert; livelib.shownInsert() -> row, slot, key of the window that is open
    -- livelib.displays(p), displayValues, displayText, displayCurve: meters, reductions and curves of Akai's and AIR's plugins
  end
  livelib.setMode("track")                     -- the Q-Links
end
```

- Call it from the script only (that is the main thread of the MPC). Status -1 means it was another thread.
- A row is a number of the last scan. A track keeps it in later scans, also when another script scans; a row can be empty. `livelib.key(name)` makes the key of a track from its name; what changes a track wants both, so
  it never hits another one.
- Once `scan()` has given a number the next call starts a new scan. Keep the number.
- `livelib.read(path)`, `write`, `exists`, `remove` and `start(program)` work on every MPC OS with Lua 5.4.
  **They have no limits:** the MPC runs as root, so any controller script can read, change or delete any file and start any program with them.
  Only install scripts that you trust.
- A status is 1 = done, 0 = not in this MPC OS, -1 = wrong thread, -2 = no such thing.

All functions with their values are described in [`live-library.lua`](live-library.lua).

## Install

Unpack the zip of a [release](https://github.com/JoeKays/mpc-live-library/releases) on the MPC and run `sh install.sh` in its folder over SSH
(`sh uninstall.sh` removes it again); `INSTALL.md` in the zip has the details. It goes to
`/data/mpc-addins/live-library/live-library.so`. A script loads it from there, so it works after a reboot too, without the patch other
add-ins need on the Live III. `INTERFACE` in `live-library.lua` is the oldest version that will do: a newer library keeps everything older
scripts use. For a web page there is the [Live Web Server](https://github.com/JoeKays/mpc-live-web-server).

## Build and test

```
python build.py      # build/live-library.so for the MPC, with zig from the mpc-plugin-builder-sdk next to this repository
sh test.sh           # Linux: stand-ins with the class names and offsets of the MPC, and the files with a real Lua
```

## Not from Akai

No software or firmware of Akai Professional or inMusic comes with it. The library only holds short patterns of instructions, to recognize a function
of the MPC before it calls it. This project is not connected with Akai Professional or inMusic and not
endorsed by them. Akai Professional and MPC are trademarks of inMusic Brands, Inc.
