// Prueba offline del motor: renderiza varios escenarios y revisa NaN, picos y silencio.
#include "../Source/Sub4Engine.h"
#include <cstdio>
#include <cstring>
using namespace sub4;

struct Stat { float peak = 0, rms = 0; bool bad = false; };
static Stat render (Engine& e, int samples, int block = 128)
{
    std::vector<float> L ((size_t) block), R ((size_t) block);
    Stat s; double acc = 0; long n = 0;
    for (int done = 0; done < samples; done += block)
    {
        e.process (L.data(), R.data(), block);
        for (int i = 0; i < block; ++i)
        {
            if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i])) s.bad = true;
            s.peak = std::max (s.peak, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i])));
            acc += L[(size_t) i] * L[(size_t) i]; ++n;
        }
    }
    s.rms = (float) std::sqrt (acc / (double) n);
    return s;
}
static void init (Params& p)
{
    p = Params();
    p.osc[0] = { Saw, 0, 0, 4, 0, 22, .7f, .7f };
    p.osc[1] = { Saw, 0, 0, 1, 7, 0, 0, .45f };
    p.osc[2] = { Square, 0, 0, 1, 0, 0, 0, .6f };
    p.osc[3] = { Sine, -1, 0, 1, 0, 0, 0, .6f };
}
static int fails = 0;
static void check (const char* name, bool ok, const Stat& s)
{
    std::printf ("%-34s peak=%.3f rms=%.4f %s\n", name, s.peak, s.rms, ok ? "OK" : "FALLO");
    if (! ok) ++fails;
}

int main()
{
    const double sr = 48000;
    { Engine e; e.prepare (sr); init (e.p); e.noteOn (60, .8f); auto s = render (e, 48000); check ("nota simple", ! s.bad && s.rms > .01f && s.peak <= 1.f, s); }
    { Engine e; e.prepare (sr); init (e.p); e.noteOn (60, .8f); render (e, 24000); e.noteOff (60); render (e, 96000);
      auto s = render (e, 4800); check ("silencio tras release", ! s.bad && s.peak < 1e-3f && e.activeVoices() == 0, s); }
    { Engine e; e.prepare (sr); init (e.p); for (int i = 0; i < 20; ++i) e.noteOn (40 + i, 1.f);
      auto s = render (e, 48000); check ("20 notas (robo de voces)", ! s.bad && s.peak <= 1.f && e.activeVoices() <= kMaxVoices, s); }
    { Engine e; e.prepare (sr); init (e.p); e.p.distMix = .5f; e.p.phsMix = .5f; e.p.choMix = .5f; e.p.dlyMix = .4f; e.p.revMix = .5f;
      e.p.eqLow = 9; e.p.eqHigh = -9; e.p.eqMid = 6; e.p.cmpRatio = 8; e.noteOn (48, 1.f); e.noteOn (55, 1.f);
      auto s = render (e, 96000); check ("todos los efectos", ! s.bad && s.rms > .01f && s.peak <= 1.f, s); }
    for (int t = 0; t < 6; ++t)
    { Engine e; e.prepare (sr); init (e.p); e.p.filt[0].type = t; e.p.filt[1].type = t; e.p.filt[0].res = 1.f; e.p.filt[0].cutoff = 300; e.p.filt[0].env = 4800;
      e.noteOn (36, 1.f); auto s = render (e, 48000); char nm[48]; std::snprintf (nm, 48, "filtro tipo %d resonancia max", t);
      check (nm, ! s.bad && s.peak <= 1.f, s); }
    for (int w = 0; w < 5; ++w)
    { Engine e; e.prepare (sr); init (e.p); for (auto& o : e.p.osc) o.wave = w; e.noteOn (72, 1.f); auto s = render (e, 24000);
      char nm[48]; std::snprintf (nm, 48, "onda %d", w); check (nm, ! s.bad && s.rms > .005f, s); }
    { Engine e; e.prepare (sr); init (e.p); e.p.arpOn = true; e.p.arpRate = 2; e.p.bpm = 120; e.noteOn (60, 1.f); e.noteOn (64, 1.f); e.noteOn (67, 1.f);
      auto s = render (e, 96000); check ("arpegiador", ! s.bad && s.rms > .005f, s); e.noteOff (60); e.noteOff (64); e.noteOff (67);
      render (e, 48000); auto z = render (e, 4800); check ("arp silencio al soltar", z.peak < 1e-3f, z); }
    { Engine e; e.prepare (sr); init (e.p); e.p.voiceMode = Legato; e.p.glide = .2f; e.noteOn (48, 1.f); render (e, 4800); e.noteOn (60, 1.f);
      auto s = render (e, 24000); check ("legato con portamento", ! s.bad && s.rms > .01f && e.activeVoices() == 1, s); }
    { Engine e; e.prepare (sr); init (e.p); e.p.lfo[0] = { LSine, DCut, 4.f, 1.f }; e.p.lfo[1] = { LSquare, DAmp, 7.f, 1.f };
      e.setBend (1.f); e.setModWheel (1.f); e.noteOn (60, 1.f); auto s = render (e, 48000); check ("LFOs, bend y rueda", ! s.bad && s.rms > .005f, s); }
    { Engine e; e.prepare (sr); init (e.p); e.p.master = 1.f; for (auto& o : e.p.osc) { o.vol = 1.f; o.uni = 8; o.det = 100; }
      for (int i = 0; i < 8; ++i) e.noteOn (36 + i * 3, 1.f); auto s = render (e, 48000); check ("saturacion maxima (limitador)", ! s.bad && s.peak <= 1.f, s); }
    for (int bs : { 1, 7, 64, 513 })
    { Engine e; e.prepare (sr); init (e.p); e.noteOn (60, .8f); auto s = render (e, 5000 / bs * bs + bs, bs); char nm[48]; std::snprintf (nm, 48, "tamano de bloque %d", bs); check (nm, ! s.bad && s.rms > .005f, s); }
    { Engine e; e.prepare (44100); init (e.p); e.noteOn (60, .8f); auto s = render (e, 44100); check ("44.1 kHz", ! s.bad && s.rms > .01f, s); }
    { Engine e; e.prepare (192000); init (e.p); e.p.revMix = .3f; e.p.dlyMix = .3f; e.noteOn (60, .8f); auto s = render (e, 96000); check ("192 kHz", ! s.bad && s.rms > .01f, s); }
    std::printf (fails ? "\n%d PRUEBAS FALLARON\n" : "\nTODAS LAS PRUEBAS PASARON\n", fails);
    return fails ? 1 : 0;
}
