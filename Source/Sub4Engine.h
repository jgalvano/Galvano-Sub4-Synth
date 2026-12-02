// Galvano Sub4 Synth - motor de audio en C++ puro (sin dependencias de JUCE).
// 4 osciladores PolyBLEP con unisono, 2 filtros SVF, 2 envolventes, 2 LFO,
// arpegiador y cadena de efectos. Se puede compilar y probar por separado.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sub4
{
constexpr float kPi = 3.14159265358979323846f;
constexpr int kMaxUni = 8;
constexpr int kMaxVoices = 8;
constexpr int kCtrlRate = 8; // los parametros de voz se recalculan cada 8 muestras

enum Wave { Saw = 0, Square, Triangle, Sine, Noise };
enum FType { LP12 = 0, LP24, HP12, BP, Notch, FOff };
enum LfoWave { LSine = 0, LTri, LSaw, LSquare };
enum LfoDest { DOff = 0, DCut, DPitch, DAmp };
enum VMode { Poly = 0, Mono, Legato };
enum ArpMode { Up = 0, Down, UpDown, Random, Chord };

struct OscParams { int wave = 0, oct = 0, semi = 0, uni = 1; float fine = 0, det = 0, stereo = 0, vol = 0; };
struct FilterParams { int type = 0; float cutoff = 5000, res = .1f, key = .3f, env = 0; };
struct EnvParams { float a = .01f, d = .4f, s = .7f, r = .3f; };
struct LfoParams { int wave = 0, dest = 0; float rate = .5f, depth = .3f; };

struct Params
{
    OscParams osc[4];
    FilterParams filt[2];
    EnvParams ampEnv, modEnv{ .01f, .5f, .2f, .3f };
    LfoParams lfo[2];
    float mix = 0, glide = 0, master = .7f;
    int voiceMode = 0;
    bool arpOn = false;
    int arpMode = 0, arpRate = 2, arpOct = 1;
    float arpGate = .6f, bpm = 124.f;
    float distAmt = .3f, distMix = 0;
    float phsRate = .4f, phsDepth = .6f, phsFb = .35f, phsMix = 0;
    float choRate = .7f, choDepth = .6f, choMix = 0;
    float eqLow = 0, eqMid = 0, eqHigh = 0;
    float dlyTime = 363.f, dlyFb = .35f, dlyMix = 0;
    float revSize = 2.2f, revDamp = .5f, revMix = 0;
    float cmpThr = -12.f, cmpRatio = 3.f;
};

inline float noteFreq (float n) { return 440.f * std::exp2 ((n - 69.f) / 12.f); }

struct Rng
{
    uint32_t s = 22222u;
    inline float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.f / 8388608.f) - 1.f; }
};

//==============================================================================
struct Env
{
    enum St { Idle, Atk, Dec, Rel };
    St st = Idle;
    float level = 0, aInc = 0, dCoef = 0, s = 0, rCoef = 0, rSec = .3f;

    void on (const EnvParams& e, float sr)
    {
        aInc = 1.f / (std::max (e.a, .003f) * sr);
        dCoef = std::exp (-1.f / ((std::max (e.d, .005f) / 3.f) * sr));
        s = e.s; rSec = std::max (e.r, .005f); st = Atk;
    }
    void off (float sr, bool fast)
    {
        if (st == Idle) return;
        rCoef = std::exp (-1.f / (((fast ? .03f : rSec) / 3.f) * sr));
        st = Rel;
    }
    inline float tick()
    {
        switch (st)
        {
            case Atk: level += aInc; if (level >= 1.f) { level = 1.f; st = Dec; } break;
            case Dec: level = s + (level - s) * dCoef; break;
            case Rel: level *= rCoef; if (level < 1e-4f) { level = 0; st = Idle; } break;
            default: level = 0; break;
        }
        return level;
    }
};

struct SvfC
{
    float g = 0, k = 1, a1 = 1, a2 = 0, a3 = 0;
    void set (float fc, float kk, float sr)
    {
        g = std::tan (kPi * std::min (fc, .45f * sr) / sr);
        k = kk; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
};
struct SvfS { float ic1 = 0, ic2 = 0; };
inline void svf (const SvfC& c, SvfS& s, float v0, float& lo, float& bp, float& hi)
{
    const float v3 = v0 - s.ic2;
    const float v1 = c.a1 * s.ic1 + c.a2 * v3;
    const float v2 = s.ic2 + c.a2 * s.ic1 + c.a3 * v3;
    s.ic1 = 2.f * v1 - s.ic1; s.ic2 = 2.f * v2 - s.ic2;
    lo = v2; bp = v1; hi = v0 - c.k * v1 - v2;
}

inline float polyblep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

//==============================================================================
struct DelayLine
{
    std::vector<float> b; int w = 0;
    void init (int n) { b.assign ((size_t) std::max (n, 4), 0.f); w = 0; }
    inline void push (float x) { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
    inline float read (float d) const
    {
        const int n = (int) b.size();
        float r = (float) w - std::min (std::max (d, 1.f), (float) (n - 2));
        if (r < 0) r += (float) n;
        const int i = (int) r; const float f = r - (float) i;
        const int j = i + 1 >= n ? 0 : i + 1;
        return b[(size_t) i] * (1.f - f) + b[(size_t) j] * f;
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
    void shelf (bool high, float f, float dB, float sr)
    {
        const float A = std::pow (10.f, dB / 40.f), w = 2.f * kPi * f / sr, cs = std::cos (w), sn = std::sin (w);
        const float al = sn / 2.f * std::sqrt (2.f), sq = 2.f * std::sqrt (A) * al;
        float a0;
        if (! high)
        {
            b0 = A * ((A + 1) - (A - 1) * cs + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sq);
            a0 = (A + 1) + (A - 1) * cs + sq; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sq;
        }
        else
        {
            b0 = A * ((A + 1) + (A - 1) * cs + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sq);
            a0 = (A + 1) - (A - 1) * cs + sq; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sq;
        }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    void peak (float f, float q, float dB, float sr)
    {
        const float A = std::pow (10.f, dB / 40.f), w = 2.f * kPi * f / sr, cs = std::cos (w), al = std::sin (w) / (2.f * q);
        const float a0 = 1 + al / A;
        b0 = (1 + al * A) / a0; b1 = (-2 * cs) / a0; b2 = (1 - al * A) / a0; a1 = (-2 * cs) / a0; a2 = (1 - al / A) / a0;
    }
    inline float tick (float x, int ch)
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }
};

struct Comb
{
    std::vector<float> b; int i = 0; float store = 0;
    void init (int n) { b.assign ((size_t) std::max (n, 2), 0.f); i = 0; store = 0; }
    inline float tick (float in, float fb, float d1)
    {
        const float out = b[(size_t) i];
        store = out * (1.f - d1) + store * d1;
        b[(size_t) i] = in + store * fb;
        if (++i >= (int) b.size()) i = 0;
        return out;
    }
};
struct Allpass
{
    std::vector<float> b; int i = 0;
    void init (int n) { b.assign ((size_t) std::max (n, 2), 0.f); i = 0; }
    inline float tick (float in)
    {
        const float bo = b[(size_t) i], out = -in + bo;
        b[(size_t) i] = in + bo * .5f;
        if (++i >= (int) b.size()) i = 0;
        return out;
    }
};

//==============================================================================
class Engine
{
public:
    Params p;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int dl = (int) (sr * .1f);
        for (int c = 0; c < 2; ++c)
        {
            choD[c][0].init (dl); choD[c][1].init (dl);
            dly[c].init ((int) (sr * 2.1f));
        }
        static const int ct[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        static const int at[4] = { 556, 441, 341, 225 };
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 8; ++i) { combLen[c][i] = (int) ((ct[i] + c * 23) * sr / 44100.f); comb[c][i].init (combLen[c][i]); }
            for (int i = 0; i < 4; ++i) ap[c][i].init ((int) ((at[i] + c * 23) * sr / 44100.f));
        }
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = Voice();
        arpHeld.clear(); monoStack.clear(); arpCount = 0; arpStep = 0; sustainDown = false;
        bend = 0; modWheel = 0; lfoPh[0] = lfoPh[1] = 0; lastArpOn = false;
        for (auto& l : phsZ) for (auto& z : l) z = 0.f;
        for (int c = 0; c < 2; ++c) { phsFb[c] = 0; dlyLp[c] = 0; for (auto& b : eq) { b.z1[c] = 0; b.z2[c] = 0; } }
        cmpEnv = 0; limG = 1; lastRevSize = -1; lastRevDamp = -1;
        for (int c = 0; c < 2; ++c)
        {
            for (auto& d : choD[c]) std::fill (d.b.begin(), d.b.end(), 0.f);
            std::fill (dly[c].b.begin(), dly[c].b.end(), 0.f);
            for (auto& x : comb[c]) std::fill (x.b.begin(), x.b.end(), 0.f);
            for (auto& x : ap[c]) std::fill (x.b.begin(), x.b.end(), 0.f);
        }
    }

    void setHostBpm (double bpm) { hostBpm = (float) bpm; }
    void setBend (float x) { bend = std::max (-1.f, std::min (1.f, x)); }
    void setModWheel (float x) { modWheel = std::max (0.f, std::min (1.f, x)); }
    int activeVoices() const { int n = 0; for (auto& v : voices) if (v.on) ++n; return n; }

    void noteOn (int note, float vel)
    {
        if (p.arpOn) { arpAdd (note); return; }
        if (p.voiceMode == Poly)
        {
            for (auto& v : voices) if (v.on && v.gate && v.offCount < 0 && v.note == note) release (v, true);
            start (alloc(), note, vel, -1.f);
        }
        else
        {
            monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
            monoStack.push_back (note);
            Voice& v = voices[0];
            if (p.voiceMode == Legato && v.on && v.gate) { v.noteTgt = (float) note; v.note = note; }
            else start (v, note, vel, p.glide > 0 ? (v.on ? v.noteCur : lastMono) : -1.f);
            lastMono = (float) note;
        }
    }

    void noteOff (int note)
    {
        arpRemove (note);
        if (p.voiceMode == Poly)
        {
            for (auto& v : voices)
                if (v.on && v.gate && v.offCount < 0 && v.note == note)
                {
                    if (sustainDown) v.held = true; else release (v, false);
                }
        }
        else
        {
            monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
            Voice& v = voices[0];
            if (! v.on || ! v.gate) return;
            if (! monoStack.empty()) { v.noteTgt = (float) monoStack.back(); v.note = monoStack.back(); lastMono = v.noteTgt; }
            else if (sustainDown) v.held = true;
            else release (v, false);
        }
    }

    void sustain (bool down)
    {
        sustainDown = down;
        if (! down) for (auto& v : voices) if (v.held) { v.held = false; release (v, false); }
    }

    void allNotesOff()
    {
        arpHeld.clear(); monoStack.clear();
        for (auto& v : voices) if (v.on) { v.held = false; release (v, false); }
    }

    //==========================================================================
    void process (float* outL, float* outR, int n)
    {
        updateBlock();
        const float masterG = p.master;
        for (int i = 0; i < n; ++i)
        {
            arpClock();
            for (int k = 0; k < 2; ++k)
            {
                float ph = lfoPh[k];
                float v = 0;
                switch (p.lfo[k].wave)
                {
                    case LSine: v = std::sin (2.f * kPi * ph); break;
                    case LTri: v = 4.f * std::fabs (ph - .5f) - 1.f; break;
                    case LSaw: v = 2.f * ph - 1.f; break;
                    default: v = ph < .5f ? 1.f : -1.f; break;
                }
                lfoV[k] = v;
                ph += p.lfo[k].rate / sr; if (ph >= 1.f) ph -= 1.f; lfoPh[k] = ph;
            }
            float l = 0, r = 0;
            for (auto& v : voices) if (v.on) voiceTick (v, l, r);
            l *= .5f; r *= .5f;
            fxTick (l, r);
            l *= masterG; r *= masterG;
            // limitador final
            const float pk = std::max (std::fabs (l), std::fabs (r));
            const float tgt = pk > .98f ? .98f / pk : 1.f;
            limG = tgt < limG ? tgt : limG + (tgt - limG) * .0008f;
            l *= limG; r *= limG;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0; }
            outL[i] = std::max (-1.f, std::min (1.f, l));
            outR[i] = std::max (-1.f, std::min (1.f, r));
        }
    }

private:
    struct Voice
    {
        bool on = false, gate = false, held = false;
        int note = 60, offCount = -1; float vel = 1; uint32_t age = 0;
        float noteCur = 60, noteTgt = 60;
        Env amp, mod;
        float ph[4][kMaxUni] = {}, inc[4][kMaxUni] = {}, gl[4][kMaxUni] = {}, gr[4][kMaxUni] = {};
        int cnt[4] = { 0, 0, 0, 0 };
        SvfC fc[2][2]; SvfS fs[2][2][2];
        int ctrl = 0; float tremG = 1.f;
    };

    float sr = 44100.f, hostBpm = 0, bend = 0, modWheel = 0, lfoPh[2] = { 0, 0 }, lfoV[2] = { 0, 0 };
    std::array<Voice, kMaxVoices> voices;
    uint32_t ageCounter = 0; Rng rng; bool sustainDown = false;
    std::vector<int> monoStack; float lastMono = 60;
    std::vector<int> arpHeld; int arpStep = 0; double arpCount = 0; bool lastArpOn = false;

    // efectos
    float phsZ[2][4] = {}, phsFb[2] = { 0, 0 }, phsPh = 0, choPh = 0;
    DelayLine choD[2][2], dly[2]; float dlyLp[2] = { 0, 0 };
    Biquad eq[3]; float eqCache[3] = { 1e9f, 1e9f, 1e9f };
    Comb comb[2][8]; Allpass ap[2][4]; int combLen[2][8] = {}; float combFb[8] = {}, lastRevSize = -1, lastRevDamp = -1, revDamp1 = .2f;
    float cmpEnv = 0, limG = 1;

    //==========================================================================
    Voice& alloc()
    {
        for (auto& v : voices) if (! v.on) return v;
        Voice* best = nullptr;
        for (auto& v : voices) if (v.gate && (! best || v.age < best->age)) best = &v;
        if (! best) for (auto& v : voices) if (! best || v.age < best->age) best = &v;
        return *best;
    }
    void start (Voice& v, int note, float vel, float from)
    {
        if (! v.on)
        {
            v = Voice(); v.on = true;
            for (int s = 0; s < 4; ++s) for (int u = 0; u < kMaxUni; ++u) v.ph[s][u] = .5f + .5f * rng.next();
        }
        v.gate = true; v.held = false; v.offCount = -1; v.note = note; v.noteTgt = (float) note;
        v.noteCur = from >= 0 ? from : (float) note; v.vel = vel; v.age = ++ageCounter;
        v.amp.on (p.ampEnv, sr); v.mod.on (p.modEnv, sr); v.ctrl = 0;
    }
    void release (Voice& v, bool fast)
    {
        v.gate = false; v.offCount = -1; v.amp.off (sr, fast); v.mod.off (sr, fast);
    }

    //==========================================================================
    void arpAdd (int note)
    {
        if (std::find (arpHeld.begin(), arpHeld.end(), note) == arpHeld.end()) arpHeld.push_back (note);
        if (arpHeld.size() == 1) { arpStep = 0; arpCount = 0; }
    }
    void arpRemove (int note) { arpHeld.erase (std::remove (arpHeld.begin(), arpHeld.end(), note), arpHeld.end()); }
    float currentBpm() const { return hostBpm > 1.f ? hostBpm : p.bpm; }
    double stepSamples() const
    {
        static const float div[4] = { 1.f, .5f, .25f, .125f };
        return 60.0 / currentBpm() * div[std::max (0, std::min (3, p.arpRate))] * sr;
    }
    void arpClock()
    {
        if (! p.arpOn || arpHeld.empty()) { arpCount = 0; return; }
        if (--arpCount > 0) return;
        const double step = stepSamples();
        arpCount += step;
        std::vector<int> base (arpHeld); std::sort (base.begin(), base.end());
        std::vector<int> seq;
        for (int o = 0; o < std::max (1, p.arpOct); ++o) for (int n : base) seq.push_back (n + 12 * o);
        if (p.arpMode == Down) std::reverse (seq.begin(), seq.end());
        else if (p.arpMode == UpDown && seq.size() > 2) for (int i = (int) seq.size() - 2; i >= 1; --i) seq.push_back (seq[(size_t) i]);
        std::vector<int> notes;
        if (p.arpMode == Chord) notes = base;
        else
        {
            const size_t idx = p.arpMode == Random ? (size_t) ((rng.next() * .5f + .5f) * (float) seq.size()) % seq.size()
                                                   : (size_t) arpStep % seq.size();
            notes.push_back (seq[idx]); ++arpStep;
        }
        for (int n : notes)
        {
            Voice& v = alloc();
            start (v, n, .85f, -1.f);
            v.offCount = std::max (1, (int) (step * p.arpGate));
        }
    }

    //==========================================================================
    void updateBlock()
    {
        if (lastArpOn && ! p.arpOn) arpHeld.clear();
        if (! lastArpOn && p.arpOn) { for (auto& v : voices) if (v.on && v.gate) release (v, false); monoStack.clear(); }
        lastArpOn = p.arpOn;
        // EQ
        const float g[3] = { p.eqLow, p.eqMid, p.eqHigh };
        if (g[0] != eqCache[0]) { eq[0].shelf (false, 180.f, g[0], sr); eqCache[0] = g[0]; }
        if (g[1] != eqCache[1]) { eq[1].peak (1200.f, .7f, g[1], sr); eqCache[1] = g[1]; }
        if (g[2] != eqCache[2]) { eq[2].shelf (true, 6000.f, g[2], sr); eqCache[2] = g[2]; }
        // reverb
        if (p.revSize != lastRevSize || p.revDamp != lastRevDamp)
        {
            for (int i = 0; i < 8; ++i)
                combFb[i] = std::min (.985f, std::pow (10.f, -3.f * (float) combLen[0][i] / (std::max (.2f, p.revSize) * sr)));
            revDamp1 = p.revDamp * .5f;
            lastRevSize = p.revSize; lastRevDamp = p.revDamp;
        }
    }

    void voiceCtrl (Voice& v)
    {
        // portamento
        if (p.glide > 0.f) v.noteCur += (v.noteTgt - v.noteCur) * (1.f - std::exp (-(float) kCtrlRate / ((p.glide / 3.f) * sr)));
        else v.noteCur = v.noteTgt;
        const float me = v.mod.level;
        const float depth1 = std::min (1.f, p.lfo[0].depth + (p.lfo[0].dest != DOff ? modWheel * .5f : 0.f));
        float cutCents = 0, pitchCents = 0, trem = 1.f;
        for (int k = 0; k < 2; ++k)
        {
            const float d = k == 0 ? depth1 : p.lfo[1].depth;
            switch (p.lfo[k].dest)
            {
                case DCut: cutCents += lfoV[k] * d * 4800.f; break;
                case DPitch: pitchCents += lfoV[k] * d * d * 1200.f; break;
                case DAmp: trem += lfoV[k] * d * .5f; break;
                default: break;
            }
        }
        v.tremG = std::max (0.f, trem);
        for (int s = 0; s < 4; ++s)
        {
            const OscParams& o = p.osc[s];
            const bool noise = o.wave == Noise;
            const int n = o.vol < .002f ? 0 : (noise ? 1 : std::max (1, std::min (kMaxUni, o.uni)));
            v.cnt[s] = n;
            const float slotG = n ? o.vol * .5f / std::sqrt ((float) n) : 0.f;
            for (int u = 0; u < n; ++u)
            {
                const float sp = n > 1 ? (float) u / (float) (n - 1) * 2.f - 1.f : 0.f;
                const float cents = (float) o.oct * 1200.f + (float) o.semi * 100.f + o.fine + sp * o.det + bend * 200.f + pitchCents;
                v.inc[s][u] = std::min (.45f, noteFreq (v.noteCur + cents / 100.f) / sr);
                const float ang = (sp * o.stereo + 1.f) * kPi * .25f;
                v.gl[s][u] = std::cos (ang) * slotG; v.gr[s][u] = std::sin (ang) * slotG;
            }
        }
        for (int part = 0; part < 2; ++part)
        {
            const FilterParams& f = p.filt[part];
            const float fc = f.cutoff * std::exp2 (f.key * (v.noteCur - 60.f) / 12.f + (f.env * me + cutCents) / 1200.f);
            const float r = f.res * f.res;
            const float k1 = 2.f - 1.96f * r, k2 = 1.4f;
            v.fc[part][0].set (std::max (20.f, std::min (20000.f, fc)), (f.type == BP || f.type == Notch) ? 2.f - 1.9f * r : k1, sr);
            v.fc[part][1].set (std::max (20.f, std::min (20000.f, fc)), k2, sr);
        }
    }

    inline float oscTick (int wave, float& ph, float inc)
    {
        float out;
        switch (wave)
        {
            case Saw: out = 2.f * ph - 1.f - polyblep (ph, inc); break;
            case Square:
            {
                out = ph < .5f ? 1.f : -1.f;
                out += polyblep (ph, inc);
                float t2 = ph + .5f; if (t2 >= 1.f) t2 -= 1.f;
                out -= polyblep (t2, inc);
                break;
            }
            case Triangle: out = 4.f * std::fabs (ph - .5f) - 1.f; break;
            case Sine: out = std::sin (2.f * kPi * ph); break;
            default: out = rng.next(); break;
        }
        ph += inc; if (ph >= 1.f) ph -= 1.f;
        return out;
    }

    void voiceTick (Voice& v, float& outL, float& outR)
    {
        if (v.ctrl == 0) voiceCtrl (v);
        if (++v.ctrl >= kCtrlRate) v.ctrl = 0;
        if (v.offCount > 0 && --v.offCount == 0) release (v, false);

        const float ea = v.amp.tick();
        v.mod.tick();
        if (v.amp.st == Env::Idle) { v.on = false; return; }

        const float mixG[2] = { std::cos (p.mix * kPi * .5f), std::sin (p.mix * kPi * .5f) };
        float sumL = 0, sumR = 0;
        for (int part = 0; part < 2; ++part)
        {
            if (mixG[part] < .001f) continue;
            float l = 0, r = 0;
            for (int s = part * 2; s < part * 2 + 2; ++s)
                for (int u = 0; u < v.cnt[s]; ++u)
                {
                    const float o = oscTick (p.osc[s].wave, v.ph[s][u], v.inc[s][u]);
                    l += o * v.gl[s][u]; r += o * v.gr[s][u];
                }
            const int type = p.filt[part].type;
            if (type != FOff)
            {
                float in[2] = { l, r }, out[2];
                for (int ch = 0; ch < 2; ++ch)
                {
                    float lo, bp, hi;
                    svf (v.fc[part][0], v.fs[part][0][ch], in[ch], lo, bp, hi);
                    float y = lo;
                    if (type == LP24) { float l2, b2, h2; svf (v.fc[part][1], v.fs[part][1][ch], lo, l2, b2, h2); y = l2; }
                    else if (type == HP12) y = hi;
                    else if (type == BP) y = bp * v.fc[part][0].k;
                    else if (type == Notch) y = lo + hi;
                    out[ch] = y;
                }
                l = out[0]; r = out[1];
            }
            sumL += l * mixG[part]; sumR += r * mixG[part];
        }
        const float g = ea * (.2f + .8f * v.vel) * v.tremG;
        const float oL = sumL * g, oR = sumR * g;
        if (! std::isfinite (oL) || ! std::isfinite (oR)) { v = Voice(); return; }
        outL += oL; outR += oR;
    }

    //==========================================================================
    static inline void mixEqPower (float mix, float& dry, float& wet)
    {
        dry = std::cos (mix * kPi * .5f); wet = std::sin (mix * kPi * .5f);
    }

    void fxTick (float& l, float& r)
    {
        float x[2] = { l, r };
        // distorsion
        if (p.distMix > .001f)
        {
            const float k = 1.f + p.distAmt * 30.f, nk = 1.f / std::tanh (k);
            float d, w; mixEqPower (p.distMix, d, w);
            for (int c = 0; c < 2; ++c) x[c] = x[c] * d + std::tanh (k * x[c]) * nk * w;
        }
        // phaser
        if (p.phsMix > .001f)
        {
            static const float base[4] = { 400.f, 900.f, 1900.f, 4000.f };
            const float lf = std::sin (2.f * kPi * phsPh);
            phsPh += p.phsRate / sr; if (phsPh >= 1.f) phsPh -= 1.f;
            float d, w; mixEqPower (p.phsMix, d, w);
            for (int c = 0; c < 2; ++c)
            {
                float y = x[c] + phsFb[c] * p.phsFb;
                for (int s = 0; s < 4; ++s)
                {
                    const float f = std::min (.45f * sr, base[s] * std::exp2 (lf * p.phsDepth * 2800.f / 1200.f));
                    const float t = std::tan (kPi * f / sr), a = (t - 1.f) / (t + 1.f);
                    const float o = a * y + phsZ[c][s];
                    phsZ[c][s] = y - a * o;
                    y = o;
                }
                phsFb[c] = y;
                x[c] = x[c] * d + y * w;
            }
        }
        // chorus
        if (p.choMix > .001f)
        {
            const float lf = std::sin (2.f * kPi * choPh);
            choPh += p.choRate / sr; if (choPh >= 1.f) choPh -= 1.f;
            const float m = p.choDepth * .006f * sr;
            const float t0 = .019f * sr + lf * m, t1 = .027f * sr - lf * m;
            float d, w; mixEqPower (p.choMix, d, w);
            const float in = (x[0] + x[1]) * .5f;
            for (int c = 0; c < 2; ++c) { choD[c][0].push (x[c]); choD[c][1].push (x[c]); }
            (void) in;
            const float tl = choD[0][0].read (t0), tr = choD[1][1].read (t1);
            x[0] = x[0] * d + tl * w; x[1] = x[1] * d + tr * w;
        }
        // ecualizador
        if (eqCache[0] != 0.f || eqCache[1] != 0.f || eqCache[2] != 0.f)
            for (int c = 0; c < 2; ++c) { x[c] = eq[0].tick (x[c], c); x[c] = eq[1].tick (x[c], c); x[c] = eq[2].tick (x[c], c); }
        // delay
        if (p.dlyMix > .001f)
        {
            float d, w; mixEqPower (p.dlyMix, d, w);
            const float t = p.dlyTime * .001f * sr;
            for (int c = 0; c < 2; ++c)
            {
                const float y = dly[c].read (t);
                dlyLp[c] += .45f * (y - dlyLp[c]);
                dly[c].push (x[c] + dlyLp[c] * p.dlyFb);
                x[c] = x[c] * d + dlyLp[c] * w;
            }
        }
        // reverb
        if (p.revMix > .001f)
        {
            float d, w; mixEqPower (p.revMix, d, w);
            const float in = (x[0] + x[1]) * .015f;
            float wet[2];
            for (int c = 0; c < 2; ++c)
            {
                float o = 0;
                for (int i = 0; i < 8; ++i) o += comb[c][i].tick (in, combFb[i], revDamp1);
                for (int i = 0; i < 4; ++i) o = ap[c][i].tick (o);
                wet[c] = o * 3.f;
            }
            x[0] = x[0] * d + wet[0] * w; x[1] = x[1] * d + wet[1] * w;
        }
        // compresor
        {
            const float pk = std::max (std::fabs (x[0]), std::fabs (x[1]));
            const float a = pk > cmpEnv ? 1.f - std::exp (-1.f / (.005f * sr)) : 1.f - std::exp (-1.f / (.16f * sr));
            cmpEnv += (pk - cmpEnv) * a;
            const float db = 20.f * std::log10 (cmpEnv + 1e-9f), over = db - p.cmpThr;
            if (over > 0.f)
            {
                const float gain = std::pow (10.f, -over * (1.f - 1.f / std::max (1.f, p.cmpRatio)) / 20.f);
                x[0] *= gain; x[1] *= gain;
            }
        }
        l = x[0]; r = x[1];
    }
};

} // namespace sub4
