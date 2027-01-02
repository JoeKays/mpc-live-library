-- live-library.lua: what the script API of the MPC does not offer. For controller scripts: copy the closure below into yours (the MPC loads
-- one signed file, there is no require), or have a script do it. The work is done by live-library.so, which has to be installed once
-- for all scripts. It uses undocumented functions of the MPC software: an MPC OS it does not know gives nil or status 0, not a guess.
--
-- Call everything from the script (OnLoad, HandleTimer...), that is the main thread of the MPC. Rows are numbers of the last scan.
-- A key is made from a track's name (M.key), so a changed list of tracks never hits the wrong one. A status is a number: 1 = done,
-- 0 = not in this MPC OS, -1 = wrong thread, -2 = no such thing (another track, clip or value), -3 see there.
return (function()
  local M = { INTERFACE = 10, PATHS = { "/data/mpc-addins/live-library/live-library.so" } }
  local fn, file
  local function low(v) return v & 0xFFFFFFFF end
  local function ask(f, cmd, a, b, c, d)
    local ok, r = pcall(function() return { f(cmd, a or 0, b or 0, c or 0, d or 0) } end)
    return ok and #r == 5 and math.type(r[1]) == "integer" and r or nil
  end
  local function raw(cmd, a, b, c, d) return fn and ask(fn, cmd, a, b, c, d) or { 0, 0, 0, 0, 0 } end
  local function halves(key)
    local a, b = tostring(key):match("^(%d+):(%d+)$")
    return math.tointeger(tonumber(a)) or -1, math.tointeger(tonumber(b)) or -1
  end
  local function text(r)                                   -- 32 bytes; never half a UTF-8 character
    local s = string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5]):match("^%Z*")
    if #s > 31 then s = s:gsub("[\xC0-\xFF][\x80-\xBF]*$", "") end
    return s
  end

  -- Loads the library. -> true, or false and the reason. Asked once, the answer stays.
  function M.open()
    if fn or M.why then return fn ~= nil, M.why end
    for _, path in ipairs(M.PATHS) do
      local ok, f = pcall(function() return package.loadlib(path, "live_library_call") end)
      if ok and type(f) == "function" then
        local r = ask(f, 0)
        if r and r[1] == 1 and r[2] >= M.INTERFACE then
          fn, file, M.path, M.why = f, select(2, pcall(package.loadlib, path, "live_library_file")), path, nil
          return true
        end
        M.why = "live-library.so has an older version"
      end
    end
    M.why = M.why or "live-library.so is not installed"
    return false, M.why
  end

  -- ---------- files and programs (up to 64 KB, paths up to 299 bytes)
  local function disk(op, path, s, a)
    if type(file) ~= "function" then return nil end
    local ok, r = pcall(function() return { file(op, path, s or "", a or 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) } end)
    return ok and #r == 21 and r or nil
  end
  -- -> text, signature; nil, signature = it still has the signature you know; nil, "none" = no such file; nil, "big"; nil = no library
  function M.read(path, known)
    local r = disk(1, path)
    if not r then return nil end
    if r[4] < 0 then return nil, r[5] == 1 and "big" or "none" end
    local size, sig, t = r[4], r[4] .. ":" .. r[5], {}
    if sig == known then return nil, sig end
    for off = 0, size - 1, 128 do
      if off > 0 then r = disk(1, path, "", off) end
      if not r then return nil end
      t[#t + 1] = string.pack("<" .. ("i8"):rep(16), table.unpack(r, 6, 21))
    end
    return table.concat(t):sub(1, size), sig
  end
  function M.write(path, s, folder)                        -- all or nothing -> true or false. folder: make its folder too
    local r = disk(2, path, s, folder and 1 or 0)
    return r ~= nil and r[4] == 1
  end
  function M.exists(path)
    local r = disk(3, path)
    return r ~= nil and r[4] == 1
  end
  function M.remove(path)
    local r = disk(4, path)
    return r ~= nil and r[4] == 1
  end
  -- A program as a process of its own; it has to detach itself at once -> what it returned, 1000 + errno, 2000 + signal, nil = no library
  function M.start(program, ...)
    local r = disk(5, program, table.concat({ ... }, "\n"))
    return r and r[4]
  end

  -- ---------- tracks
  function M.key(name)
    local a, b = 2166136261, 5381
    for i = 1, #name do
      local c = name:byte(i)
      a, b = ((a ~ c) * 16777619) & 0xffffffff, (b * 33 + c) & 0xffffffff
    end
    return a .. ":" .. b
  end
  -- Looks for the tracks in the background. -> nil while it runs (call again), then how many rows there are.
  function M.scan()
    local r = raw(11, -1)
    if r[1] >= 0 then return r[1] end
  end
  -- What can be set here -> status, hardware inputs, USB inputs, output pairs (0 = not known)
  function M.routing() return table.unpack(raw(12, -1), 1, 4) end
  -- A track keeps its row in later scans, no matter which script scans.
  -- One row -> key, route; nil = the track is gone, scan again; nil, true = nothing is in this row, go on. route = output | input + 1 << 16 | monitor + 1 << 24.
  --   output: 1-8 submix, 9-24 output pair, 101-132 one output, 0 none of these. Input and monitor are 0 except on audio tracks.
  --   input: first the stereo pairs, then the single channels, hardware before USB. monitor: 0 off, 1 in, 2 auto, 3 merge
  function M.track(row)
    local r = raw(11, row)
    if r[5] == 1 then return r[3] .. ":" .. r[4], r[2] end
    return nil, r[5] == 2
  end
  -- what = "output", "input" or "monitor" -> status. The MPC does it a moment later, look at the route then.
  function M.setRoute(what, row, key, value) return raw(what == "output" and 12 or what == "input" and 13 or 14, row, value, halves(key))[1] end
  -- "Send To" of a MIDI track -> the key of the other track, "" = none, nil = it cannot send, or not known
  function M.sendTo(row)
    local r = raw(16, row)
    if r[2] > 0 then return r[2] == 1 and "" or r[3] .. ":" .. r[4] end
  end
  -- target = row and key of the other track, nil = none -> status, -3 = it would send to itself in the end
  function M.setSendTo(row, key, target, targetKey)
    return raw(15, row, target and target + 1 | halves(targetKey) << 16 or 0, halves(key))[1]
  end
  -- The levels of up to four rows, after the fader, 1.0 = 0 dB -> status, { [i] = { left, right, velocity } } for what is known. Left and
  -- right are nil without audio, velocity (0-127) without notes. quiet: read only, switch no meter of the MPC on (a window is open).
  function M.meters(rows, quiet)
    local p, out = {}, {}
    for i = 1, 4 do p[i] = (rows[i] or -1) < 0 and -1 or rows[i] | (quiet and 1 << 16 or 0) end
    local r = raw(29, table.unpack(p))
    for i = 1, r[1] == 1 and 4 or 0 do
      local v = r[i + 1]
      if p[i] >= 0 and v ~= 0 then
        local audio, notes = v >> 48 & 1 == 1, v >> 49 & 1 == 1
        out[i] = { audio and (v & 0xFFFFF) / 1e5 or nil, audio and (v >> 20 & 0xFFFFF) / 1e5 or nil, notes and v >> 40 & 0xFF or nil }
      end
    end
    return r[1], out
  end
  -- The same for the input of audio tracks: what comes in, before the monitor and the inserts, so with the monitor off too
  -- -> status, { [i] = { left, right, highLeft, highRight } }; nothing for all other tracks. The levels fall by 60 dB a second, a short
  -- peak is gone before a script looks. The high ones stay until M.resetInput (or the MPC) forgets them: 1/1000 steps, up to 2.047
  function M.inputMeters(rows, quiet)
    local p, out = {}, {}
    for i = 1, 4 do p[i] = (rows[i] or -1) < 0 and -1 or rows[i] | (quiet and 1 << 16 or 0) end
    local r = raw(47, table.unpack(p))
    for i = 1, r[1] == 1 and 4 or 0 do
      local v = r[i + 1]
      if v >> 62 & 1 == 1 then out[i] = { (v & 0xFFFFF) / 1e5, (v >> 20 & 0xFFFFF) / 1e5, (v >> 40 & 0x7FF) / 1000, (v >> 51 & 0x7FF) / 1000 } end
    end
    return r[1], out
  end
  function M.resetInput(row, key) return raw(48, row, halves(key))[1] end                 -- -> status

  -- ---------- insert effects, slot 0 = the first
  -- -> how many slots there are (0 = not known, or another track), name ("" = no name known, nil = empty), is it on
  function M.insert(row, slot, key)
    local r = raw(22, row, slot, halves(key))
    if r[1] & 0x200 == 0 then return math.min(r[1] & 0xFF, 8) end
    return math.min(r[1] & 0xFF, 8), text(r), r[1] & 0x100 ~= 0
  end
  -- The MPC opens the window of the effect. -> status, and three numbers that say what was found
  function M.openInsert(row, slot, key) return table.unpack(raw(23, row, slot, halves(key)), 1, 4) end

  -- The effect whose window the MPC opened last -> row, slot, key; nil, status (-2 = none yet, or its track is new: scan again). It stays when the window
  -- is closed, so ask only while mpc.engineMode.CurrentPopup.value is "Insert Effect Parameter Edit"
  function M.shownInsert()
    local r = raw(46)
    if r[1] ~= 1 then return nil, r[1] end
    return r[2], r[3], r[4] .. ":" .. r[5]
  end

  -- ---------- plugins and their parameters: instruments and insert effects, those of Akai and AIR as well as VSTs
  -- place 0 = the instrument of a plugin track, 1-4 = insert effect -> { name, count, id, ... } for the functions below; nil, status (-2 = there is none).
  -- Parameters are numbers from 0, their values 0 to 1. Status -3 = there is another plugin now (ask M.plugin again), or no such parameter.
  function M.plugin(row, key, place)
    local a, b = halves(key)
    local r = raw(33, row, place, a, b)
    if r[1] & 0xFF ~= 1 or r[1] < 0 then return nil, r[1] end
    local p = { row = row, key = key, place = place, name = text(r), count = r[1] >> 8 & 0xFFFF, id = r[1] >> 32, page = row | r[1] >> 32 << 32, a = a, b = b }
    if #p.name > 28 then p.name = M.paramText(p, 0, "plugin") or p.name end
    return p
  end
  function M.paramValues(p, from, to)                      -- -> { [n] = value } for n = from to `to`, or nil, status
    local out = {}
    for n = from, math.min(to, p.count - 1), 8 do
      local r = raw(34, p.page, p.place | n << 8, p.a, p.b)
      if r[1] ~= 1 then return nil, r[1] end
      local v = { string.unpack("<ffffffff", string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5])) }
      for i = 0, math.min(7, to - n, p.count - 1 - n) do out[n + i] = v[i + 1] end
    end
    return out
  end
  local TEXT = { name = 0, value = 1, unit = 2, plugin = 3 }
  function M.paramText(p, n, what)                         -- "name", "value" (as the MPC shows it) or "unit" -> text, or nil, status
    local s = ""
    for part = 0, 3 do
      local r = raw(35, p.page, p.place | n << 8 | TEXT[what] << 20 | part << 24, p.a, p.b)
      if r[1] ~= 1 then return nil, r[1] end
      local piece = string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5]):match("^%Z*")
      s = s .. piece
      if #piece < 32 then return s end
    end
    return (s:gsub("[\xC0-\xFF][\x80-\xBF]*$", ""))
  end
  -- The text the parameter would have with this value, nothing is set -> text, or nil, status (0 = this plugin cannot tell, as VSTs). With
  -- M.paramInfo that makes the list of a menu: value = i / (steps - 1)
  function M.paramTextAt(p, n, value)
    local s, at = "", string.unpack("<I4", string.pack("<f", math.max(0, math.min(1, value)))) << 32
    for part = 0, 3 do
      local r = raw(43, p.page, p.place | n << 8 | part << 24 | at, p.a, p.b)
      if r[1] ~= 1 then return nil, r[1] end
      local piece = string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5]):match("^%Z*")
      s = s .. piece
      if #piece < 32 then return s end
    end
    return (s:gsub("[\xC0-\xFF][\x80-\xBF]*$", ""))
  end
  function M.paramInfo(p, n)                               -- -> { steps, list (a switch or a list, no knob), default }, or nil, status
    local r = raw(37, p.page, p.place | n << 8, p.a, p.b)
    if r[1] ~= 1 then return nil, r[1] end
    return { steps = r[2], list = r[3] == 1, default = (string.unpack("<f", string.pack("<I4", low(r[4])))) }
  end
  -- The MPC does it a moment later -> status. touched: M.touchParam said before that a finger is on this knob
  function M.setParam(p, n, value, touched)
    return raw(36, p.page, p.place | n << 8 | (touched and 1 << 20 or 0) | string.unpack("<I4", string.pack("<f", math.max(0, math.min(1, value)))) << 32, p.a, p.b)[1]
  end

  -- A finger on the knob (true) or off it again (false) -> status. The MPC writes automation, when the track is set to Write, only from knobs that
  -- are touched: touch, M.setParam(p, n, value, true) as often as you like, let go. Never forget the end, also when a page is closed
  function M.touchParam(p, n, on) return raw(42, p.page, p.place | n << 8 | (on and 1 << 20 or 0), p.a, p.b)[1] end

  -- The presets of a plugin, as in its list on the MPC. They are numbers from 0
  function M.presets(p)                                    -- -> how many, the one that is chosen; or nil, status
    local r = raw(44, p.page, p.place, p.a, p.b)
    if r[1] ~= 1 then return nil, r[1] end
    return r[2], r[3]
  end
  function M.presetName(p, n)                              -- -> text, or nil, status
    local s = ""
    for part = 0, 3 do
      local r = raw(44, p.page, p.place | 1 << 20 | part << 24 | n << 32, p.a, p.b)
      if r[1] ~= 1 then return nil, r[1] end
      local piece = string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5]):match("^%Z*")
      s = s .. piece
      if #piece < 32 then return s end
    end
    return (s:gsub("[\xC0-\xFF][\x80-\xBF]*$", ""))
  end
  -- Loads it -> status. An instrument takes it a quarter of a second later. What was changed in the plugin is gone, there is no undo for it
  function M.setPreset(p, n) return raw(45, p.page, p.place | n << 32, p.a, p.b)[1] end

  -- What a plugin only shows: meters, gain reduction, texts, curves. Akai's and AIR's have that, VSTs do not.
  -- -> { { name, type = "number", "text", "picture" or "curve", low, high, points }, ... } from 0; empty when there is nothing; nil, status. Takes two
  --    to four calls for each, so ask once. The numbers go from low to high, for a level that is -100 to 0 dB
  local SHOWN = { [0] = "number", "text", "picture", "curve" }
  function M.displays(p)
    local out, count = {}, 1
    local n = 0
    while n < count do
      local s, r = ""
      for part = 0, 3 do
        r = raw(38, p.page, p.place | n << 8 | part << 24, p.a, p.b)
        if r[1] < 1 or r[1] & 0xFF ~= 1 then return nil, r[1] end
        local piece = string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5]):match("^%Z*")
        s = s .. piece
        if #piece < 32 then break end
      end
      count = r[1] >> 8 & 0xFFFF
      if count == 0 then return out end
      local d = raw(40, p.page, p.place | n << 8, p.a, p.b)
      if d[1] ~= 1 then return nil, d[1] end
      local low, high = string.unpack("<ff", string.pack("<i8", d[2]))
      out[n] = { name = s, type = SHOWN[r[1] >> 24 & 0xFF] or "?", low = low, high = high, points = d[3] }
      n = n + 1
    end
    return out
  end
  function M.displayValues(p, count)                       -- the numbers of the first `count` -> { [n] = number }, or nil, status
    local out = {}
    for n = 0, count - 1, 8 do
      local r = raw(39, p.page, p.place | n << 8, p.a, p.b)
      if r[1] ~= 1 then return nil, r[1] end
      local v = { string.unpack("<ffffffff", string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5])) }
      for i = 0, math.min(7, count - 1 - n) do out[n + i] = v[i + 1] end
    end
    return out
  end
  function M.displayText(p, n)                             -- what a display of the type "text" says now -> text, or nil, status
    local s = ""
    for part = 0, 3 do
      local r = raw(38, p.page, p.place | n << 8 | 1 << 20 | part << 24, p.a, p.b)
      if r[1] < 1 or r[1] & 0xFF ~= 1 then return nil, r[1] end
      local piece = string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5]):match("^%Z*")
      s = s .. piece
      if #piece < 32 then return s end
    end
    return (s:gsub("[\xC0-\xFF][\x80-\xBF]*$", ""))
  end
  function M.displayCurve(p, n, points, want)              -- -> { [1] = ... } about `want` of its points, evenly; or nil, status
    local out, step, have, v = {}, math.max(1, (points - 1) / math.max(1, want - 1)), -1, nil
    local at = 0.0
    while math.floor(at + 0.5) < points do
      local i = math.floor(at + 0.5)
      if i >> 3 ~= have then
        have = i >> 3
        local r = raw(41, p.page, p.place | n << 8 | have << 35, p.a, p.b)
        if r[1] ~= 1 then return nil, r[1] end
        v = { string.unpack("<ffffffff", string.pack("<i8i8i8i8", r[2], r[3], r[4], r[5])) }
      end
      out[#out + 1] = v[(i & 7) + 1]
      at = at + step
    end
    return out
  end

  -- ---------- settings
  -- -> { fixed, launch, to, arm, tap, arrange, bars, metronome, quantise }, or nil, reason (1-3, see live-library.h; 0 = no library), engines found.
  --    quantise: 1 off, 2-5 8 4 2 1 bars, 7-9 1/4 1/8 1/16; 0 or less = not known, and why
  function M.settings()
    local r = raw(17)
    if r[1] ~= 1 then return nil, r[2], r[3] end
    local v = r[2]
    return { fixed = v & 15, launch = v >> 4 & 15, to = v >> 8 & 15, arm = v >> 12 & 15, tap = v >> 16 & 15, arrange = v >> 20 & 15,
      bars = r[3], metronome = r[4], quantise = r[5] > 0 and r[5] - 1 or r[5] }
  end
  -- Call this before engine.SetUserSetting: that loads all settings as they were saved last. -> status
  function M.saveSettings() return raw(18)[1] end
  function M.setQuantise(x) return raw(21, x)[1] end

  -- ---------- clip matrix: column = track (0 = the first), row 0 = the arrangement
  -- w columns from x and h rows from y -> clip states [column << 8 | row], row states [row], positions [column] (0-250 of the clip's
  -- length, 255 = nothing plays); nil = not in this MPC OS. The states are the numbers of the MPC, docs/PROTOCOL.md of mpc-oxi-e16 has the list.
  function M.states(x, y, w, h)
    if not fn then return nil end
    local st, row, pos = {}, {}, {}
    for r = y, y + h - 1, 4 do
      for c = x, x + w - 1, 16 do
        local ok, on, a, b, d, e = pcall(fn, 19, c, r, 0, 0)
        if not ok or on ~= 1 then return nil end
        for i, v in ipairs({ a, b, d, e }) do
          for k = 0, 15 do st[c + k << 8 | r + i - 1] = v >> 4 * k & 15 end
        end
      end
    end
    for i = 0, math.max((w - 1) // 24, (h - 1) // 16) do
      local ok, on, v, a, b, d = pcall(fn, 20, x + 24 * i, y + 16 * i, 0, 0)
      if not ok or on ~= 1 then return nil end
      for k = 0, 15 do row[y + 16 * i + k] = v >> 4 * k & 15 end
      for n, p in ipairs({ a, b, d }) do
        for k = 0, 7 do pos[x + 24 * i + 8 * (n - 1) + k] = p >> 8 * k & 255 end
      end
    end
    return st, row, pos
  end
  local function signature(v) if v == 0 then return 4, 960 end return v & 0xFFFF, v >> 16 & 0xFFFF end    -- beats of a bar, pulses of a beat
  -- One clip, all positions in pulses -> { from, to, ls, le (loop), color, q (launch quantisation), mode, loop, legato, can (what can be
  -- set, a bit each), n (beats of a bar), p (pulses of a beat) }, or nil, status
  function M.clip(c, r)
    local v = raw(24, c, r)
    if v[1] ~= 1 then return nil, v[1] end
    local n, p = signature(v[5])
    return { from = low(v[2]), to = v[2] >> 32, ls = low(v[3]), le = v[3] >> 32, color = low(v[4]), q = v[4] >> 32 & 255, mode = v[4] >> 40 & 15,
      loop = v[4] >> 44 & 1, legato = v[4] >> 45 & 1, can = v[4] >> 48 & 127, n = n, p = p }
  end
  -- One row -> { color (-1 = none), act (follow action + 1, 0 = none), pos (when, pulses), bpm (0 = none), snap (1 = has a snapshot) }, or nil, status
  function M.row(r)
    local v = raw(25, r)
    if v[1] ~= 1 then return nil, v[1] end
    local bpm = v[4] >> 32 & 1 == 1 and string.unpack("<f", string.pack("<I4", low(v[4]))) or 0
    if not (bpm >= 20 and bpm <= 1000) then bpm = 0 end
    return { color = v[2] >> 32 & 1 == 1 and v[2] & 0xFFFFFF or -1, act = v[3] >> 32, pos = low(v[3]), bpm = bpm, snap = v[4] >> 33 & 1 }
  end
  function M.rowName(r)                                    -- at most 32 bytes, nil = not known
    local v = raw(26, r)
    return v[1] == 1 and text(v) or nil
  end
  -- The arrangement -> { ls, le (loop), punch (-1 = not known), pin, out, n, p }, or nil, status
  function M.arrangement()
    local v = raw(27)
    if v[1] ~= 1 then return nil, v[1] end
    local n, p = signature(v[5])
    local function at(x) return ((x & 0xFFFFF) * n + (x >> 20 & 0xFFF)) * p + (x >> 32 & 0xFFFF) end
    local no = v[3] < 0
    return { ls = low(v[2]), le = v[2] >> 32, punch = no and -1 or v[3] >> 62 & 1, pin = no and 0 or at(v[3]), out = no and 0 or at(v[4]), n = n, p = p }
  end
  -- -> status; Undo on the MPC knows it. Clip: "mode", "quantise", "colour" (0xAARRGGBB), "legato", "loop"
  local CLIP, ROW = { mode = 0, quantise = 1, colour = 2, legato = 3, loop = 4 }, { snapshot = 17, clearSnapshot = 18, clearTempo = 19 }
  function M.setClip(what, c, r, value) return raw(28, CLIP[what], c | r << 16, value)[1] end
  function M.setArrangementLoop(startOrEnd, pulses) return raw(28, startOrEnd == "start" and 5 or 6, 0, pulses)[1] end
  function M.setFollow(r, action, pulses) return raw(28, 16, r << 16, (action or 0) - 1, pulses)[1] end     -- action as in M.row, 0 = none
  function M.doRow(what, r) return raw(28, ROW[what], r << 16)[1] end                     -- "snapshot", "clearSnapshot", "clearTempo"

  -- ---------- Q-Link mode and LEARN
  M.MODES = { [0] = "screen", "project1", "project2", "track", "padScene", "padParameter", "trackFx", "midi", "volume", "pan", "send1", "send2",
    "send3", "send4", "stepSequencer" }
  M.BEHAVIOUR = { [0] = "none", "toggle", "trigger" }
  local EMPTY = 2147483647                                 -- the parameter of an empty assignment
  local MODE, BEH = {}, {}
  for i, n in pairs(M.MODES) do MODE[n] = i end
  for i, n in pairs(M.BEHAVIOUR) do BEH[n] = i end
  -- q = a Q-Link (0-15) or nil -> { mode, learn, add, range, behaviour, targets }, or nil, status, reason. Status -2 = still looking, ask again.
  --   targets (nil = this mode has none) = { { id, param } or false for an empty one, ... }: id stays the same as long as the project is open
  function M.qlinks(q)
    local r = raw(30, q or -1)
    if r[1] ~= 1 then return nil, r[1], r[2] end
    local x = r[2]
    local st = { mode = M.MODES[x & 0xFF], learn = x & 0x100 ~= 0, add = x & 0x200 ~= 0, range = x & 0x400 ~= 0, behaviour = M.BEHAVIOUR[x >> 12 & 3] }
    if r[3] < 0 then return st end
    st.targets = {}
    for n = 1, math.min(r[3], 16) do
      local t = raw(31, q, n - 1)
      st.targets[n] = t[1] == 1 and t[2] ~= EMPTY and { id = string.format("%x|%d|%d", t[4], t[2], t[3]), param = t[2] } or false
    end
    return st
  end
  function M.setMode(name) return MODE[name] and raw(32, 0, MODE[name])[1] or -2 end      -- all of these -> status
  function M.setLearn(on) return raw(32, 1, on and 1 or 0)[1] end
  function M.setAdd(on) return raw(32, 2, on and 1 or 0)[1] end
  function M.setRange(on) return raw(32, 3, on and 1 or 0)[1] end
  function M.setBehaviour(name) return BEH[name] and raw(32, 4, BEH[name])[1] or -2 end
  function M.removeTarget(q, n, param) return raw(32, 5, q, n - 1, param or EMPTY)[1] end -- the n-th of M.qlinks, -3 = it is another one now
  return M
end)()
