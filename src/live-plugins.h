// live-plugins.h - the parameters of every plugin of a track: instruments and insert effects, those of Akai and AIR as well as VSTs.
// Part of live-library.h.
//
// All of them are a juce::AudioPluginInstance, so one set of virtual functions reads names, values and texts. Setting goes through
// Program::setParameter, as for an output: the MPC hands the value to the audio thread and tells its own screen.
//
// Every command needs the track (page, nameHash1, nameHash2 as in cmd 11) and `x`:
//   bits 0-7 place: 0 the instrument of the track, 1-4 insert effect; bits 8-19 parameter n; the rest depends on the command.
//   The page has the number of the plugin from cmd 33 in bits 32 and up, so nothing ever reaches another plugin loaded since.
// Lua: live_library_call(33, page, x, h1, h2) -> (1 | parameters << 8 | number << 32, n0, n1, n2, n3): what is there; n = name, 32 bytes
// Lua: live_library_call(34, page, x, h1, h2) -> (1, v0, v1, v2, v3): the values of n to n + 7 as floats 0..1, two in each
// Lua: live_library_call(35, page, x, h1, h2) -> (1, t0, t1, t2, t3): a text, 32 bytes. Bits 20-23: 0 name, 1 value, 2 unit of the parameter,
//   3 name of the plugin; bits 24-27: 0 the first 32 bytes, 1 the next ...
// Lua: live_library_call(36, page, x, h1, h2) -> status: sets n to the float in bits 32-63. Bit 20: as the finger that cmd 42 put there
// Lua: live_library_call(37, page, x, h1, h2) -> (1, steps, is it a switch or list, default value as float, 0)
//
// What a plugin only shows: meters, gain reduction, texts, curves. Akai's and AIR's have a list of them beside the parameters, VSTs do not. n = number of
// the display in bits 8-19 of x
// Lua: live_library_call(38, page, x, h1, h2) -> (1 | displays << 8 | type of n << 24, t0, t1, t2, t3): a text as in cmd 35. Bits 20-23: 0 name,
//   1 what a display of type 1 says now. Type 0 number, 1 text, 2 picture, 3 curve. Without displays it is 1 and no text
// Lua: live_library_call(39, page, x, h1, h2) -> (1, v0, v1, v2, v3): the numbers of n to n + 7 as floats, as they are (0 for the other types)
// Lua: live_library_call(40, page, x, h1, h2) -> (1, lowest and highest number as two floats, points of the curve, 0, 0)
// Lua: live_library_call(41, page, x, h1, h2) -> (1, v0, v1, v2, v3): eight points of the curve n as floats, from point `x >> 32` on
//
// Lua: live_library_call(42, page, x, h1, h2) -> status: bit 20 = 1 a finger touches the knob of n, 0 it lets go. The MPC records automation only
//   from a knob that is touched. Every touch needs its end
// Lua: live_library_call(43, page, x, h1, h2) -> (1, t0, t1, t2, t3): the text n would have with the value in bits 32-63, a float. Nothing is set. Parts as
//   in cmd 35. Akai's and AIR's own plugins know it, others give 0
// Lua: live_library_call(44, page, x, h1, h2) -> bits 20-23 of x = 0: (1, presets, the one that is chosen, 0, 0); 1: (1, t0, t1, t2, t3) the name of the
//   preset in bits 32-63, parts as in cmd 35
// Lua: live_library_call(45, page, x, h1, h2) -> status: loads the preset in bits 32-63, as the list on the screen of the MPC does. An instrument takes
//   it a quarter of a second later
// status 0 not in this firmware, -1 not the main thread, -2 another track or no plugin there, -3 another plugin now, or no such parameter
#ifndef LIVE_PLUGINS_H
#define LIVE_PLUGINS_H

namespace livelib {

constexpr uint64_t kInstrument = 0x2f10;                // PluginProgram: shared_ptr of the plugin, control block right behind it
constexpr uint64_t kGetName = 0x10, kGetCount = 0xc0, kGetParamName = 0xc8, kGetValue = 0xd8, kGetText = 0x108, kGetSteps = 0x118, kIsDiscrete = 0x120,
    kGetDefault = 0x128, kGetLabel = 0x130;             // places in the vtable of a plugin
constexpr uint64_t kInstrumentGet = 0x150, kInsertValid = 0x18;
constexpr uint32_t kInstrumentPart = 0x100, kInstrumentFirst = 0x1000, kInsertFirst = 0x6000;
constexpr int kMaxParams = 4096;
constexpr uint64_t kShowCount = 0x10, kShowName = 0x18, kShowType = 0x20, kShowValue = 0x28, kShowRange = 0x30, kShowText = 0x38, kShowCurve = 0x48;
constexpr int kMaxDisplays = 256, kMaxPoints = 4096;    // the vtable of AudioPluginInstanceExtendedInformation, another base of the plugin

// What these functions are in juce::AudioProcessor itself. Each plugin has its own, but at the same places.
struct PluginWord { uint64_t slot; int word; uint32_t is; };
constexpr PluginWord kPluginWords[] = {
    { 0xc0, 1, 0xb9411c00 }, { 0xc0, 2, 0xd65f03c0 }, { 0xc8, 6, 0xb9411c03 }, { 0xc8, 18, 0x52804001 }, { 0xc8, 19, 0xf9401442 },
    { 0xd8, 1, 0xb9411c02 }, { 0xd8, 8, 0xf9400821 }, { 0x108, 15, 0xf9406083 }, { 0x108, 24, 0x52808002 }, { 0x108, 25, 0xf9408863 },
    { 0x118, 1, 0xb9411c02 }, { 0x118, 8, 0xf9401c21 }, { 0x120, 1, 0xb9411c02 }, { 0x120, 8, 0xf9402021 }, { 0x128, 1, 0xb9411c02 },
    { 0x128, 8, 0xf9401021 }, { 0x130, 6, 0xb9411c03 }, { 0x130, 18, 0xf9401821 }, { 0x140, 1, 0xb9411c02 }, { 0x140, 8, 0xf9400c21 },
};

// The functions AudioPluginInstanceExtendedInformation has itself: a number is 0, its range 0 to 1, a curve has no points
constexpr PluginWord kDisplayWords[] = {
    { 0x28, 1, 0x0f000400 }, { 0x28, 2, 0xd65f03c0 }, { 0x30, 1, 0x1e2e1001 }, { 0x30, 2, 0x0f000400 }, { 0x48, 1, 0xd2800000 }, { 0x48, 2, 0xd2800001 },
};

// AudioPluginInstanceExtendedParameterText, one more base of them: the text of a parameter for any value. The class itself has no code, so one of AIR's
// is looked at: it keeps the value (s0) and the place for the text (x8)
constexpr uint64_t kTextAt = 0x10;
constexpr PluginWord kTextWords[] = {
    { 0x10, 0, 0xd503233f }, { 0x10, 14, 0x1e204008 }, { 0x10, 20, 0xaa0803f5 },
};

// The presets are the programs of juce::AudioProcessor. That class has no code for them, so one of Akai's is looked at. They are loaded through the
// PluginWrapper, a base of PluginProgram and InsertEffect: it tells the screen and the project
constexpr uint64_t kPresetCount = 0x168, kPresetNow = 0x170, kPresetName = 0x180, kPresetSet = 0x58;
constexpr PluginWord kPresetWords[] = {
    { 0x168, 1, 0xa9580002 }, { 0x168, 9, 0xd65f03c0 }, { 0x170, 1, 0xb9416800 }, { 0x170, 2, 0xd65f03c0 }, { 0x178, 9, 0xb9416a61 }, { 0x178, 13, 0x6b14003f },
    { 0x180, 6, 0xb9416803 }, { 0x180, 12, 0x6b01007f },
};
constexpr PluginWord kPresetInstrument[] = { { 0x58, 8, 0x910bc014 }, { 0x58, 11, 0x2a0103f6 }, { 0x58, 57, 0x12001c14 } };
constexpr PluginWord kPresetInsert[] = { { 0x58, 9, 0xf9406800 }, { 0x58, 15, 0xf940b821 }, { 0x58, 38, 0xf940bc42 } };

// PluginProgram and InsertEffect listen to their plugin as a juce::AudioProcessorListener: a value, touched, let go. What their functions do first:
// they store the number and the value of the parameter, and ask whether this is the main thread
constexpr uint64_t kSayValue = 0x10, kSayTouch = 0x20, kSayLetGo = 0x28;
constexpr PluginWord kTouchInstrument[] = { { 0x10, 16, 0xb90013e2 }, { 0x10, 18, 0xbd0017e0 }, { 0x10, 23, 0xd53bd041 }, { 0x20, 19, 0xb90013e2 }, { 0x20, 25, 0xd53bd041 }, { 0x28, 18, 0xb90013e2 }, { 0x28, 23, 0xd53bd041 } };
constexpr PluginWord kTouchInsert[] = { { 0x10, 17, 0xb90013f4 }, { 0x10, 18, 0xbd0017e0 }, { 0x10, 23, 0xd53bd041 }, { 0x20, 19, 0xb90013e2 }, { 0x20, 25, 0xd53bd041 }, { 0x28, 17, 0xb90013e2 }, { 0x28, 22, 0xd53bd041 } };

inline uint64_t g_instrumentVt = 0, g_insertVt = 0;     // classes whose way to the plugin was checked
inline uint64_t g_touchVt[2] = {};                      // and those of the listener in them
inline uint64_t g_wrapVt[2] = {};                       // and of the PluginWrapper

template <size_t N>
inline bool findWords(const char* mangled, const PluginWord (&words)[N])
{
#if defined(__aarch64__)
    std::vector<unsigned char> buf(kChunk);
    for (const uint64_t vt : findVtables(mangled, buf.data()))
    {
        bool good = true;
        for (const PluginWord& w : words)
        {
            uint32_t v = 0;
            const uint64_t fn = peek(vt + w.slot);
            good = good && fn && !(fn & 3) && vstPeek(&v, (const void*)(uintptr_t)(fn + (uint64_t)w.word * 4), 4) && v == w.is;
        }
        if (good) return true;
    }
#else
    (void)mangled; (void)words;
#endif
    return false;
}
inline bool g_displays = false, g_texts = false, g_presets = false;
inline bool findPlugins()                               // after readRegions()
{
    if (!findWords("N4juce14AudioProcessorE", kPluginWords)) return false;
    g_displays = findWords("38AudioPluginInstanceExtendedInformation", kDisplayWords);
    g_texts = findWords("14H3MPCSynthBase", kTextWords);
    g_presets = findWords("30AudioPluginInstanceWithPresets", kPresetWords);
    return true;
}

// Where `mangled` is in the class of this type information, as an offset from its start; -1 = it is no base of it
inline int64_t baseAt(uint64_t ti, const char* mangled, int depth = 0)
{
    const size_t n = strlen(mangled) + 1;
    char name[48] = {};
    const uint64_t np = ti ? peek(ti + 8) : 0;
    if (!np || depth > 16 || n > sizeof name) return -1;
    if (vstPeek(name, (const void*)(uintptr_t)np, n) && !memcmp(name, mangled, n)) return 0;
    const uint64_t next = peek(ti + 0x10);
    const uint32_t flags = (uint32_t)next, count = (uint32_t)(next >> 32);
    if (flags >= 4 || !count) return next ? baseAt(next, mangled, depth + 1) : -1;      // one base at 0
    for (uint32_t i = 0; i < count && i < 32; ++i)      // flags, count, then { type, offset << 8 | virtual | public << 1 }
    {
        const int64_t where = (int64_t)peek(ti + 0x18 + 16 * (uint64_t)i + 8);
        if (where & 1) continue;
        const int64_t in = baseAt(peek(ti + 0x18 + 16 * (uint64_t)i), mangled, depth + 1);
        if (in >= 0) return in + (where >> 8);
    }
    return -1;
}

inline bool isPlugin(uint64_t p)                        // the pointer has to be that part of the object
{
    static uint64_t known[16] = {};
    static int next = 0;
    const uint64_t vt = p && !(p & 7) ? peek(p) : 0;
    if (!vt) return false;
    for (const uint64_t k : known) if (k == vt) return true;
    int64_t top = 1;
    if (!vstPeek(&top, (const void*)(uintptr_t)(vt - 16), 8) || baseAt(peek(vt - 8), "N4juce19AudioPluginInstanceE") != -top) return false;
    known[next++ & 15] = vt;
    return true;
}

// Another base of a plugin, 0 = it has none: 0 what it shows, 1 the texts of its parameters
inline uint64_t partOf(uint64_t p, int which)
{
    static struct { uint64_t vt; int64_t at; } all[2][16] = {};
    static int nexts[2] = {};
    auto& known = all[which];
    int& next = nexts[which];
    const uint64_t vt = peek(p);
    if (!vt) return 0;
    for (const auto& k : known) if (k.vt == vt) return k.at ? p + (uint64_t)k.at : 0;
    int64_t top = 1, at = 0;
    if (!vstPeek(&top, (const void*)(uintptr_t)(vt - 16), 8)) return 0;
    const int64_t in = baseAt(peek(vt - 8), which ? "40AudioPluginInstanceExtendedParameterText" : "38AudioPluginInstanceExtendedInformation");
    if (in >= 0)
    {
        int64_t back = 1;
        const uint64_t own = peek(p + (uint64_t)(top + in));
        if (own && vstPeek(&back, (const void*)(uintptr_t)(own - 16), 8) && back == -in) at = top + in;    // the object agrees
    }
    known[next++ & 15] = { vt, at };
    return at ? p + (uint64_t)at : 0;
}

// a juce::String as its functions return it: a pointer to the text, 16 bytes before it an atomic count of the other owners
struct HostString
{
    const char* text = nullptr;
    HostString() {}
    HostString(const HostString&) = delete;
    HostString& operator=(const HostString&) = delete;
    ~HostString()
    {
        if (!text) return;
        int* count = (int*)(uintptr_t)(text - 16);
        if (__atomic_load_n(count, __ATOMIC_ACQUIRE) & 0x30000000) return;      // the empty one, never freed
        if (__atomic_fetch_sub(count, 1, __ATOMIC_ACQ_REL) == 0) free(count);   // the MPC uses delete[] of libstdc++, that is free()
    }
};
static_assert(sizeof(HostString) == 8, "returned through memory");

// one more owner while we use it: a plugin that is replaced meanwhile must not go away
inline void hold(HostRef& r, uint64_t at)
{
    const uint64_t object = peek(at), control = peek(at + 8);
    if (!object) return;
    if (control)
    {
        int* use = (int*)(uintptr_t)(control + 8);
        int n = 0;
        if (!vstPeek(&n, use, 4)) return;
        do { if (n < 1 || n > 1 << 20) return; } while (!__atomic_compare_exchange_n(use, &n, n + 1, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED));
        r.control = (void*)(uintptr_t)control;
    }
    r.object = (void*)(uintptr_t)object;
}

inline bool wayKnown(uint64_t object, uint64_t slot, uint64_t& known, const PluginWord* words, int n)
{
    const uint64_t vt = peek(object);
    if (!vt || vt == known) return vt != 0;
#if defined(__aarch64__)
    const uint64_t fn = peek(vt + slot);
    for (int i = 0; i < n; ++i)
    {
        uint32_t v = 0;
        if (!fn || (fn & 3) || !vstPeek(&v, (const void*)(uintptr_t)(fn + (uint64_t)words[i].word * 4), 4) || v != words[i].is) return false;
    }
    known = vt;
    return true;
#else
    (void)slot; (void)words; (void)n;
    return false;
#endif
}

struct Plugin
{
    HostRef held;
    uint64_t prog = 0, owner = 0;                       // owner = what listens to it: the program, or the InsertEffect
    int place = 0, count = 0;
    void* self() const { return held.get(); }
    uint64_t fn(uint64_t slot) const { return peek(peek((uint64_t)(uintptr_t)self()) + slot); }
    // the address, without what is the same in all of them; never 0, and 31 bits, so that the page stays positive
    int64_t number() const { return (int64_t)((((uint64_t)(uintptr_t)self() >> 4) * 2654435761u) & 0x7fffffff) | 1; }
};

// 1 there, or a status as above. number 0 = any plugin
inline int pluginAt(Plugin& p, int64_t page, int64_t x, int64_t h1, int64_t h2)
{
    static const PluginWord instrument[] = { { 0, 1, 0x7104003f }, { 0, 7, 0x51400442 } }, insert[] = { { 0, 1, 0xf9406800 } };
    if ((pid_t)syscall(SYS_gettid) != getpid()) return -1;
    if (!g_plugins) return 0;
    const int64_t number = page >> 32 & 0x7fffffff;
    page &= 0xffffffff;
    int64_t now[5] = {};
    if (page >= (int64_t)g_routes.size()) return -2;
    const RouteTrack& r = g_routes[(size_t)page];
    if (!nameHashes(r.track, r.vt, now) || now[2] != h1 || now[3] != h2) return -2;
    p.prog = programOf(r.track);
    p.place = (int)(x & 0xff);
    if (!p.prog) return -2;
    if (p.place == 0)
    {
        if (!isClass(p.prog, "13PluginProgram")) return -2;
        if (!wayKnown(p.prog, kInstrumentGet, g_instrumentVt, instrument, 2)) return 0;
        hold(p.held, p.prog + kInstrument);
        p.owner = p.prog;
    }
    else
    {
        const uint64_t ins = peek(p.prog + kProgramInserts), slot = (uint64_t)p.place - 1;
        if (!ins || !isClass(ins, "7Inserts")) return -2;
        const uint64_t a = peek(ins + kSlotVec), b = peek(ins + kSlotVec + 8);
        if (!a || b <= a || (b - a) % 8 || slot >= (b - a) / 8 || slot > 3) return -2;
        const uint64_t fx = peek(a + 8 * slot);
        if (!fx || !peek(fx + kPluginOff)) return -2;
        if (!wayKnown(fx, kInsertValid, g_insertVt, insert, 1)) return 0;
        hold(p.held, fx + kPluginOff);
        p.owner = fx;
    }
    if (!p.held) return -2;
    if (!isPlugin((uint64_t)(uintptr_t)p.self())) return 0;
    if (number && number != p.number()) return -3;
    p.count = ((int (*)(void*))(uintptr_t)p.fn(kGetCount))(p.self());
    p.count = std::max(0, std::min(p.count, kMaxParams));
    return 1;
}

// The part of the program or the insert effect that listens to its plugin, 0 = not known here
inline uint64_t listenerOf(const Plugin& p)
{
    static struct { uint64_t vt; int64_t at; } known[8] = {};
    static int next = 0;
    const uint64_t vt = peek(p.owner);
    if (!vt) return 0;
    int64_t at = -1;
    for (const auto& k : known) if (k.vt == vt) at = k.at;
    if (at < 0)
    {
        int64_t top = 1;
        if (!vstPeek(&top, (const void*)(uintptr_t)(vt - 16), 8) || top) return 0;
        at = baseAt(peek(vt - 8), "N4juce22AudioProcessorListenerE");
        if (at <= 0) return 0;
        known[next++ & 7] = { vt, at };
    }
    const uint64_t own = peek(p.owner + (uint64_t)at);
    uint64_t& good = g_touchVt[p.place ? 1 : 0];
    if (!own) return 0;
    if (own != good)
    {
#if defined(__aarch64__)
        int64_t back = 1;
        if (!vstPeek(&back, (const void*)(uintptr_t)(own - 16), 8) || back != -at) return 0;            // the object agrees
        for (const PluginWord& w : p.place ? kTouchInsert : kTouchInstrument)
        {
            uint32_t v = 0;
            const uint64_t fn = peek(own + w.slot);
            if (!fn || (fn & 3) || !vstPeek(&v, (const void*)(uintptr_t)(fn + (uint64_t)w.word * 4), 4) || v != w.is) return 0;
        }
        good = own;
#else
        return 0;
#endif
    }
    return p.owner + (uint64_t)at;
}

// The PluginWrapper in the program or the insert effect, 0 = not known here
inline uint64_t wrapperOf(const Plugin& p)
{
    const uint64_t vt = peek(p.owner);
    int64_t top = 1;
    if (!vt || !vstPeek(&top, (const void*)(uintptr_t)(vt - 16), 8) || top) return 0;
    const int64_t at = baseAt(peek(vt - 8), "13PluginWrapper");
    const uint64_t own = at < 0 ? 0 : peek(p.owner + (uint64_t)at);
    uint64_t& good = g_wrapVt[p.place ? 1 : 0];
    if (!own) return 0;
    if (own != good)
    {
#if defined(__aarch64__)
        int64_t back = 1;
        if (!vstPeek(&back, (const void*)(uintptr_t)(own - 16), 8) || back != -at) return 0;            // the object agrees
        const uint64_t fn = peek(own + kPresetSet);
        const auto known = [&](const PluginWord& w) { uint32_t v = 0; return fn && !(fn & 3) && vstPeek(&v, (const void*)(uintptr_t)(fn + (uint64_t)w.word * 4), 4) && v == w.is; };
        if (p.place) { for (const PluginWord& w : kPresetInsert) if (!known(w)) return 0; }
        else for (const PluginWord& w : kPresetInstrument) if (!known(w)) return 0;
        good = own;
#else
        return 0;
#endif
    }
    return p.owner + (uint64_t)at;
}

struct Range { float from, to; };
struct Curve { const float* point; size_t count; };     // both come back in registers, as a juce::Range<float> and a span do

inline void displays(int cmd, const Plugin& p, int64_t x, int64_t* vals);

// 32 bytes of a text, from byte `from` on
inline void copyText(const HostString& s, int from, int64_t* vals)
{
    char out[32] = {}, c = 0;
    for (int i = 0; s.text && i < from + 32; ++i)
    {
        if (!vstPeek(&c, s.text + i, 1) || !c) break;
        if (i >= from) out[i - from] = (unsigned char)c < 32 || c == 127 ? ' ' : c;
    }
    memcpy(vals + 1, out, 32);
}

inline void presets(int cmd, const Plugin& p, int64_t x, int64_t* vals)
{
    if (!g_presets) { vals[0] = 0; return; }
    void* self = p.self();
    const int count = std::max(0, ((int (*)(void*))(uintptr_t)p.fn(kPresetCount))(self)), what = (int)(x >> 20 & 15), part = (int)(x >> 24 & 15);
    const int64_t n = (int64_t)((uint64_t)x >> 32);
    if (cmd == 44 && what == 0)
    {
        vals[1] = count;
        vals[2] = count ? ((int (*)(void*))(uintptr_t)p.fn(kPresetNow))(self) : -1;
        return;
    }
    if (n >= count || what > 1) { vals[0] = -3; return; }
    if (cmd == 44)
    {
        const HostString s = ((HostString (*)(void*, int))(uintptr_t)p.fn(kPresetName))(self, (int)n);
        copyText(s, part * 32, vals);
        return;
    }
    const uint64_t wrapper = wrapperOf(p);
    vals[0] = wrapper ? 1 : 0;
    if (wrapper) ((void (*)(void*, int))(uintptr_t)peek(peek(wrapper) + kPresetSet))((void*)(uintptr_t)wrapper, (int)n);
}

inline void plugin(int cmd, int64_t page, int64_t x, int64_t h1, int64_t h2, int64_t* vals)
{
    for (int i = 0; i < 5; ++i) vals[i] = 0;
    Plugin p;
    vals[0] = page < 0 ? -2 : pluginAt(p, page, x, h1, h2);
    if (vals[0] != 1) return;
    if (cmd > 37 && cmd < 42) return displays(cmd, p, x, vals);
    if (cmd > 43) return presets(cmd, p, x, vals);
    void* self = p.self();
    const int n = (int)(x >> 8 & 0xfff), what = (int)(x >> 20 & 15), part = (int)(x >> 24 & 15);
    auto text = [&](uint64_t slot) { return ((HostString (*)(void*, int))(uintptr_t)p.fn(slot))(self, n); };
    auto number = [&](uint64_t slot) { const float f = ((float (*)(void*, int))(uintptr_t)p.fn(slot))(self, n); return f > 0.0f ? std::min(f, 1.0f) : 0.0f; };
    if (cmd == 33 || (cmd == 35 && what == 3))
    {
        const HostString name = ((HostString (*)(const void*))(uintptr_t)p.fn(kGetName))(self);
        copyText(name, cmd == 33 ? 0 : part * 32, vals);
        if (cmd == 33) vals[0] = 1 | (int64_t)p.count << 8 | p.number() << 32;
        return;
    }
    if (n >= p.count) { vals[0] = -3; return; }
    if (cmd == 34)
    {
        float v[8] = {};
        const auto get = (float (*)(void*, int))(uintptr_t)p.fn(kGetValue);
        for (int i = 0; i < 8 && n + i < p.count; ++i) { const float f = get(self, n + i); v[i] = f > 0.0f ? std::min(f, 1.0f) : 0.0f; }     // not for NaN either
        memcpy(vals + 1, v, sizeof v);
    }
    else if (cmd == 35)
    {
        if (what > 2) { vals[0] = -3; return; }
        const HostString s = text(what == 0 ? kGetParamName : what == 1 ? kGetText : kGetLabel);
        copyText(s, part * 32, vals);
    }
    else if (cmd == 36)
    {
        const uint32_t bits = (uint32_t)((uint64_t)x >> 32);
        float to;
        memcpy(&to, &bits, 4);
        if (!(to >= 0.0f && to <= 1.0f)) { vals[0] = -3; return; }
        const uint64_t set = setterOf(p.prog);
        vals[0] = set ? 1 : 0;
        if (set) ((void (*)(void*, uint32_t, uint32_t, float))(uintptr_t)set)((void*)(uintptr_t)p.prog, p.place ? kMixer : kInstrumentPart,
            (uint32_t)n + (p.place ? kInsertFirst + 0x1000 * (uint32_t)(p.place - 1) : kInstrumentFirst), to);
        const uint64_t ear = set && (x >> 20 & 1) ? listenerOf(p) : 0;
        if (ear) ((void (*)(void*, void*, int, float))(uintptr_t)peek(peek(ear) + kSayValue))((void*)(uintptr_t)ear, self, n, to);
    }
    else if (cmd == 43)
    {
        const uint32_t bits = (uint32_t)((uint64_t)x >> 32);
        float at;
        memcpy(&at, &bits, 4);
        if (!(at >= 0.0f && at <= 1.0f)) { vals[0] = -3; return; }
        const uint64_t texts = g_texts ? partOf((uint64_t)(uintptr_t)self, 1) : 0, fn = texts ? peek(peek(texts) + kTextAt) : 0;
        vals[0] = fn && !(fn & 3) ? 1 : 0;
        if (vals[0] != 1) return;
        const HostString s = ((HostString (*)(void*, int, float))(uintptr_t)fn)((void*)(uintptr_t)texts, n, at);
        copyText(s, part * 32, vals);
    }
    else if (cmd == 42)
    {
        const uint64_t ear = listenerOf(p);
        vals[0] = ear ? 1 : 0;
        if (ear) ((void (*)(void*, void*, int))(uintptr_t)peek(peek(ear) + (x >> 20 & 1 ? kSayTouch : kSayLetGo)))((void*)(uintptr_t)ear, self, n);
    }
    else
    {
        const float d = number(kGetDefault);
        vals[1] = ((int (*)(void*, int))(uintptr_t)p.fn(kGetSteps))(self, n);
        vals[2] = ((bool (*)(const void*, int))(uintptr_t)p.fn(kIsDiscrete))(self, n) ? 1 : 0;
        memcpy(vals + 3, &d, 4);
    }
}

inline void displays(int cmd, const Plugin& p, int64_t x, int64_t* vals)
{
    if (!g_displays) { vals[0] = 0; return; }
    const uint64_t self = partOf((uint64_t)(uintptr_t)p.self(), 0);
    void* me = (void*)(uintptr_t)self;
    const int n = (int)(x >> 8 & 0xfff), what = (int)(x >> 20 & 15), part = (int)(x >> 24 & 15);
    auto fn = [&](uint64_t slot) { return (uintptr_t)peek(peek(self) + slot); };
    const int count = self ? std::max(0, std::min(((int (*)(void*))fn(kShowCount))(me), kMaxDisplays)) : 0;
    if (cmd == 38 && !count) return;                    // that is an answer
    if (n >= count) { vals[0] = -3; return; }
    auto type = [&](int i) { return ((int (*)(void*, int))fn(kShowType))(me, i); };
    if (cmd == 38)
    {
        const int t = type(n);
        vals[0] = 1 | (int64_t)count << 8 | (int64_t)(t & 255) << 24;
        if (what > 1) { vals[0] = -3; return; }
        if (what == 1 && t != 1) return;
        const HostString s = ((HostString (*)(void*, int))fn(what ? kShowText : kShowName))(me, n);
        copyText(s, part * 32, vals);
    }
    else if (cmd == 39)
    {
        float v[8] = {};
        const auto get = (float (*)(void*, int))fn(kShowValue);
        for (int i = 0; i < 8 && n + i < count; ++i) if (type(n + i) == 0) { const float f = get(me, n + i); v[i] = f - f == 0.0f ? f : 0.0f; }     // finite
        memcpy(vals + 1, v, sizeof v);
    }
    else
    {
        const Curve c = type(n) == 3 ? ((Curve (*)(void*, int))fn(kShowCurve))(me, n) : Curve{ nullptr, 0 };
        const size_t points = c.point ? std::min(c.count, (size_t)kMaxPoints) : 0;
        if (cmd == 40)
        {
            const Range r = ((Range (*)(void*, int))fn(kShowRange))(me, n);
            memcpy(vals + 1, &r, 8);
            vals[2] = (int64_t)points;
            return;
        }
        const uint64_t from = (uint64_t)x >> 32;
        float v[8] = {};
        if (from >= points || !vstPeek(v, c.point + from, 4 * std::min((size_t)8, points - (size_t)from))) { vals[0] = -3; return; }
        for (float& f : v) if (f - f != 0.0f) f = 0.0f;
        memcpy(vals + 1, v, sizeof v);
    }
}

}   // namespace livelib
#endif
