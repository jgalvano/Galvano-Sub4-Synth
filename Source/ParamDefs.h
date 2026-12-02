// Galvano Sub4 Synth - definicion unica de parametros (la usan el procesador y el editor).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace sub4
{
enum class Kind { Float, Int, Choice, Bool };
enum class Fmt { Plain, Signed, Hz, Sec, Pct, Cents, Semis, Db, Bpm, Ms, LfoHz, Ratio, SecPlain };

struct PSpec
{
    const char* id; const char* name; Kind kind;
    float mn, mx, def; bool log; Fmt fmt; const char* choices; const char* section;
};

inline juce::String formatValue (Fmt f, float v)
{
    using juce::String;
    switch (f)
    {
        case Fmt::Plain:    return String ((int) std::lround (v));
        case Fmt::Signed:   { const int i = (int) std::lround (v); return (i > 0 ? "+" : "") + String (i); }
        case Fmt::Hz:       return v >= 1000.f ? String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : String ((int) std::lround (v)) + " Hz";
        case Fmt::Sec:      return v < 1.f ? String ((int) std::lround (v * 1000.f)) + " ms" : String (v, 2) + " s";
        case Fmt::Pct:      return String ((int) std::lround (v * 100.f)) + "%";
        case Fmt::Cents:    { const int i = (int) std::lround (v); return (i > 0 ? "+" : "") + String (i) + " c"; }
        case Fmt::Semis:    { const int i = (int) std::lround (v / 100.f); return (i > 0 ? "+" : "") + String (i) + " st"; }
        case Fmt::Db:       return (v > 0.05f ? "+" : "") + String (v, 1) + " dB";
        case Fmt::Bpm:      return String ((int) std::lround (v)) + " bpm";
        case Fmt::Ms:       return String ((int) std::lround (v)) + " ms";
        case Fmt::LfoHz:    return String (v, 2) + " Hz";
        case Fmt::Ratio:    return String (v, 1) + ":1";
        case Fmt::SecPlain: return String (v, 1) + " s";
    }
    return {};
}

inline float parseValue (Fmt f, const juce::String& t)
{
    const float n = t.retainCharacters ("0123456789.-").getFloatValue();
    const bool k = t.containsIgnoreCase ("k");
    switch (f)
    {
        case Fmt::Hz:   return k ? n * 1000.f : n;
        case Fmt::Sec:  return t.containsIgnoreCase ("ms") ? n / 1000.f : n;
        case Fmt::Pct:  return n / 100.f;
        case Fmt::Semis: return n * 100.f;
        default:        return n;
    }
}

inline const std::vector<PSpec>& specs()
{
    using K = Kind; using F = Fmt;
    static const std::vector<PSpec> v = []
    {
        std::vector<PSpec> s;
        auto Fl = [&] (const char* id, const char* nm, float mn, float mx, float d, F f, bool lg, const char* sec) { s.push_back ({ id, nm, K::Float, mn, mx, d, lg, f, "", sec }); };
        auto In = [&] (const char* id, const char* nm, int mn, int mx, int d, F f, const char* sec) { s.push_back ({ id, nm, K::Int, (float) mn, (float) mx, (float) d, false, f, "", sec }); };
        auto Ch = [&] (const char* id, const char* nm, const char* ch, int d, const char* sec) { s.push_back ({ id, nm, K::Choice, 0, 0, (float) d, false, F::Plain, ch, sec }); };
        auto Bo = [&] (const char* id, const char* nm, bool d, const char* sec) { s.push_back ({ id, nm, K::Bool, 0, 1, d ? 1.f : 0.f, false, F::Plain, "", sec }); };

        const char* waves = "Sierra|Cuadrada|Triangulo|Seno|Ruido";
        struct O { const char* p; const char* title; int wave, uni; float det, str, vol, fine; };
        const O os[4] = { { "a1", "Osc A1", 0, 4, 22, .7f, .7f, 0 }, { "a2", "Osc A2", 0, 1, 0, 0, .45f, 7 },
                          { "b1", "Osc B1", 1, 1, 0, 0, .6f, 0 },    { "b2", "Osc B2", 3, 1, 0, 0, .6f, 0 } };
        static std::vector<std::string> keep; keep.reserve (128);
        auto nm = [&] (const char* p, const char* suffix) { keep.push_back (std::string (p) + suffix); return keep.back().c_str(); };
        for (int i = 0; i < 4; ++i)
        {
            const O& o = os[i]; const char* sec = o.title;
            Ch (nm (o.p, "_wave"), "Onda", waves, o.wave, sec);
            In (nm (o.p, "_oct"), "Octava", -3, 3, i == 3 ? -1 : 0, F::Signed, sec);
            In (nm (o.p, "_semi"), "Semitono", -12, 12, 0, F::Signed, sec);
            Fl (nm (o.p, "_fine"), "Fino", -100, 100, o.fine, F::Cents, false, sec);
            In (nm (o.p, "_uni"), "Voces", 1, 8, o.uni, F::Plain, sec);
            Fl (nm (o.p, "_det"), "Detune", 0, 100, o.det, F::Cents, false, sec);
            Fl (nm (o.p, "_str"), "Estereo", 0, 1, o.str, F::Pct, false, sec);
            Fl (nm (o.p, "_vol"), "Nivel", 0, 1, o.vol, F::Pct, false, sec);
        }
        for (int i = 0; i < 2; ++i)
        {
            const bool A = i == 0; const char* fp = A ? "fa" : "fb"; const char* fs = A ? "Filtro A" : "Filtro B";
            Ch (nm (fp, "_type"), "Tipo", "LP 12|LP 24|HP 12|Banda|Notch|Apagado", 0, fs);
            Fl (nm (fp, "_cut"), "Corte", 20, 20000, A ? 5000.f : 3000.f, F::Hz, true, fs);
            Fl (nm (fp, "_res"), "Resonancia", 0, 1, .1f, F::Pct, false, fs);
            Fl (nm (fp, "_key"), "Teclado", 0, 1, .3f, F::Pct, false, fs);
            Fl (nm (fp, "_env"), "Env mod", -4800, 4800, 0, F::Semis, false, fs);
        }
        Fl ("ab_mix", "A / B", 0, 1, 0, F::Pct, false, "Mezcla y voz");
        Ch ("voice_mode", "Modo", "Poli|Mono|Legato", 0, "Mezcla y voz");
        Fl ("glide", "Portamento", 0, 1.5f, 0, F::Sec, false, "Mezcla y voz");
        const struct { const char* p; const char* title; float a, d, s, r; } es[2] = { { "a", "Env volumen", .01f, .4f, .7f, .3f }, { "m", "Env modulacion", .01f, .5f, .2f, .3f } };
        for (auto& e : es)
        {
            Fl (nm (e.p, "_atk"), "Ataque", .001f, 5, e.a, F::Sec, true, e.title);
            Fl (nm (e.p, "_dec"), "Decay", .005f, 5, e.d, F::Sec, true, e.title);
            Fl (nm (e.p, "_sus"), "Sustain", 0, 1, e.s, F::Pct, false, e.title);
            Fl (nm (e.p, "_rel"), "Release", .005f, 8, e.r, F::Sec, true, e.title);
        }
        for (int k = 1; k <= 2; ++k)
        {
            const char* t = k == 1 ? "LFO 1" : "LFO 2"; const char* p = k == 1 ? "l1" : "l2";
            Ch (nm (p, "_wave"), "Onda", "Seno|Triangulo|Sierra|Cuadrada", 0, t);
            Ch (nm (p, "_dest"), "Destino", "Apagado|Corte|Tono|Volumen", 0, t);
            Fl (nm (p, "_rate"), "Velocidad", .05f, 20, k == 1 ? .5f : 5.f, F::LfoHz, true, t);
            Fl (nm (p, "_depth"), "Cantidad", 0, 1, .3f, F::Pct, false, t);
        }
        Bo ("arp_on", "Arp", false, "Arpegiador");
        Ch ("arp_mode", "Patron", "Subir|Bajar|Sube y baja|Aleatorio|Acorde", 0, "Arpegiador");
        Ch ("arp_rate", "Velocidad", "1/4|1/8|1/16|1/32", 2, "Arpegiador");
        In ("arp_oct", "Octavas", 1, 4, 1, F::Plain, "Arpegiador");
        Fl ("arp_gate", "Gate", .1f, 1, .6f, F::Pct, false, "Arpegiador");
        Fl ("bpm", "Tempo sin host", 60, 200, 124, F::Bpm, false, "Arpegiador");
        Fl ("dist_amt", "Drive", 0, 1, .3f, F::Pct, false, "Distorsion"); Fl ("dist_mix", "Mezcla", 0, 1, 0, F::Pct, false, "Distorsion");
        Fl ("phs_rate", "Velocidad", .05f, 8, .4f, F::LfoHz, true, "Phaser"); Fl ("phs_depth", "Cantidad", 0, 1, .6f, F::Pct, false, "Phaser");
        Fl ("phs_fb", "Feedback", 0, .85f, .35f, F::Pct, false, "Phaser"); Fl ("phs_mix", "Mezcla", 0, 1, 0, F::Pct, false, "Phaser");
        Fl ("cho_rate", "Velocidad", .1f, 5, .7f, F::LfoHz, true, "Chorus"); Fl ("cho_depth", "Cantidad", 0, 1, .6f, F::Pct, false, "Chorus");
        Fl ("cho_mix", "Mezcla", 0, 1, 0, F::Pct, false, "Chorus");
        Fl ("eq_low", "Graves", -12, 12, 0, F::Db, false, "Ecualizador"); Fl ("eq_mid", "Medios", -12, 12, 0, F::Db, false, "Ecualizador");
        Fl ("eq_high", "Agudos", -12, 12, 0, F::Db, false, "Ecualizador");
        Fl ("dly_time", "Tiempo", 20, 1000, 363, F::Ms, true, "Delay"); Fl ("dly_fb", "Feedback", 0, .9f, .35f, F::Pct, false, "Delay");
        Fl ("dly_mix", "Mezcla", 0, 1, 0, F::Pct, false, "Delay");
        Fl ("rev_size", "Tamano", .3f, 5, 2.2f, F::SecPlain, false, "Reverb"); Fl ("rev_damp", "Damping", 0, 1, .5f, F::Pct, false, "Reverb");
        Fl ("rev_mix", "Mezcla", 0, 1, 0, F::Pct, false, "Reverb");
        Fl ("cmp_thr", "Umbral", -40, 0, -12, F::Db, false, "Compresor"); Fl ("cmp_ratio", "Ratio", 1, 20, 3, F::Ratio, false, "Compresor");
        Fl ("master", "Volumen", 0, 1, .7f, F::Pct, false, "Master");
        return s;
    }();
    return v;
}

struct Preset { const char* name; std::vector<std::pair<const char*, float>> v; };

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p = {
        { "Supersaw Trance", { { "a1_uni", 7 }, { "a1_det", 30 }, { "a1_str", .9f }, { "a1_vol", .75f }, { "a2_uni", 5 }, { "a2_det", 22 }, { "a2_vol", .55f }, { "a2_fine", 4 },
            { "fa_cut", 6500 }, { "fa_res", .08f }, { "fa_env", 1200 }, { "m_dec", .6f }, { "m_sus", .3f }, { "a_rel", .45f }, { "cho_mix", .3f }, { "dly_mix", .22f },
            { "dly_time", 363 }, { "dly_fb", .4f }, { "rev_size", 2.4f }, { "rev_mix", .22f } } },
        { "Bajo Reese", { { "a1_oct", -1 }, { "a1_uni", 2 }, { "a1_det", 16 }, { "a1_vol", .8f }, { "a2_oct", -1 }, { "a2_uni", 2 }, { "a2_det", 16 }, { "a2_fine", 12 }, { "a2_vol", .7f },
            { "fa_type", 1 }, { "fa_cut", 420 }, { "fa_res", .28f }, { "fa_env", 2400 }, { "m_dec", .35f }, { "m_sus", .25f }, { "voice_mode", 1 }, { "glide", .06f },
            { "dist_amt", .35f }, { "dist_mix", .4f }, { "cmp_thr", -18 }, { "cmp_ratio", 4 }, { "a_rel", .15f } } },
        { "Pad Calido", { { "a1_uni", 5 }, { "a1_det", 24 }, { "a1_vol", .6f }, { "a2_wave", 2 }, { "a2_oct", 1 }, { "a2_uni", 3 }, { "a2_det", 14 }, { "a2_vol", .5f },
            { "fa_cut", 1500 }, { "fa_res", .12f }, { "fa_env", 900 }, { "m_atk", 1.5f }, { "m_dec", 1.5f }, { "m_sus", .6f }, { "a_atk", 1.1f }, { "a_dec", 1.5f },
            { "a_sus", .8f }, { "a_rel", 2 }, { "l1_dest", 1 }, { "l1_rate", .22f }, { "l1_depth", .22f }, { "cho_mix", .5f }, { "cho_rate", .4f }, { "rev_size", 4 }, { "rev_mix", .45f } } },
        { "Pluck Cristal", { { "a1_wave", 1 }, { "a1_uni", 3 }, { "a1_det", 10 }, { "a2_oct", 1 }, { "a2_uni", 2 }, { "a2_det", 8 }, { "a2_vol", .4f }, { "fa_cut", 700 },
            { "fa_res", .2f }, { "fa_env", 3600 }, { "m_atk", .002f }, { "m_dec", .28f }, { "m_sus", 0 }, { "a_atk", .002f }, { "a_dec", .4f }, { "a_sus", 0 }, { "a_rel", .3f },
            { "dly_time", 242 }, { "dly_fb", .45f }, { "dly_mix", .3f }, { "rev_mix", .25f } } },
        { "Lead Legato", { { "voice_mode", 2 }, { "glide", .09f }, { "a1_uni", 3 }, { "a1_det", 14 }, { "a2_wave", 1 }, { "a2_fine", -6 }, { "a2_vol", .4f }, { "fa_cut", 3200 },
            { "fa_res", .22f }, { "fa_env", 1800 }, { "m_dec", .4f }, { "m_sus", .5f }, { "l2_dest", 2 }, { "l2_rate", 5.6f }, { "l2_depth", .08f }, { "dly_mix", .22f },
            { "dly_fb", .35f }, { "rev_mix", .2f }, { "dist_mix", .12f } } },
        { "Arp Pulso", { { "arp_on", 1 }, { "arp_oct", 2 }, { "arp_gate", .55f }, { "a1_wave", 1 }, { "a1_uni", 2 }, { "a1_det", 10 }, { "a2_oct", 1 }, { "a2_vol", .3f },
            { "fa_cut", 1100 }, { "fa_res", .3f }, { "fa_env", 3000 }, { "m_dec", .18f }, { "m_sus", 0 }, { "a_dec", .22f }, { "a_sus", 0 }, { "a_rel", .15f },
            { "dly_time", 363 }, { "dly_mix", .3f }, { "rev_mix", .2f } } },
        { "Riser de Ruido", { { "a1_wave", 4 }, { "a1_vol", .6f }, { "a2_uni", 6 }, { "a2_det", 40 }, { "a2_vol", .3f }, { "fa_type", 3 }, { "fa_cut", 800 }, { "fa_res", .5f },
            { "l1_dest", 1 }, { "l1_rate", .15f }, { "l1_depth", .8f }, { "a_atk", 2.5f }, { "a_sus", .9f }, { "a_rel", 2 }, { "rev_size", 4.5f }, { "rev_mix", .5f } } },
        { "Init", {} }
    };
    return p;
}
} // namespace sub4
