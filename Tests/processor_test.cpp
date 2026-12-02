// Prueba del procesador JUCE completo: parametros, presets, MIDI con offsets, estado y audio finito.
#include "../Source/PluginProcessor.h"
#include <cstdio>

static int fails = 0;
static void expect (bool ok, const char* what) { std::printf ("%-52s %s\n", what, ok ? "OK" : "FALLO"); if (! ok) ++fails; }

static float peakOf (const juce::AudioBuffer<float>& b, bool& finite)
{
    float p = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
        { const float v = b.getReadPointer (c)[i]; if (! std::isfinite (v)) finite = false; p = std::max (p, std::abs (v)); }
    return p;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    Sub4Processor proc;
    proc.setPlayConfigDetails (0, 2, 48000, 256);
    proc.prepareToPlay (48000, 256);

    expect (proc.getName() == "Galvano Sub4 Synth", "nombre del plugin = Galvano Sub4 Synth");
    expect (proc.acceptsMidi() && ! proc.producesMidi(), "acepta MIDI, no lo produce");
    expect (proc.getNumPrograms() == 8, "8 presets");
    expect ((size_t) proc.getParameters().size() == sub4::specs().size(), "todos los parametros expuestos al host");

    // nota con offset de 100 muestras: silencio antes, sonido despues
    {
        proc.setCurrentProgram (7); // Init
        juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 100);
        proc.processBlock (buf, midi);
        float before = 0, after = 0;
        for (int i = 0; i < 100; ++i) before = std::max (before, std::abs (buf.getReadPointer (0)[i]));
        for (int i = 100; i < 256; ++i) after = std::max (after, std::abs (buf.getReadPointer (0)[i]));
        expect (before == 0.f && after > 0.f, "nota MIDI respeta el offset de muestra");
    }
    // todos los presets suenan y son finitos
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        bool finite = true; float pk = 0;
        for (int b = 0; b < 200; ++b)
        {
            juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer midi;
            if (b == 0) { midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 110), 0); midi.addEvent (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 110), 0); }
            proc.processBlock (buf, midi);
            pk = std::max (pk, peakOf (buf, finite));
        }
        char msg[96]; std::snprintf (msg, 96, "preset '%s' suena, finito y sin clip", proc.getProgramName (i).toRawUTF8());
        expect (finite && pk > .001f && pk <= 1.f, msg);
        juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer midi; midi.addEvent (juce::MidiMessage::allNotesOff (1), 0); proc.processBlock (buf, midi);
    }
    // guardar y restaurar estado
    {
        proc.setCurrentProgram (1);
        proc.apvts.getParameter ("fa_cut")->setValueNotifyingHost (.37f);
        const float v = proc.apvts.getRawParameterValue ("fa_cut")->load();
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        Sub4Processor other; other.setStateInformation (mb.getData(), (int) mb.getSize());
        expect (std::abs (other.apvts.getRawParameterValue ("fa_cut")->load() - v) < 1e-3f && other.getCurrentProgram() == 1, "estado se guarda y restaura");
    }
    // editor se crea y mide
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        expect (ed != nullptr && ed->getWidth() > 800 && ed->getHeight() > 500 && ed->getHeight() < 1000, "editor se crea con tamano valido");
        std::printf ("   editor: %d x %d\n", ed->getWidth(), ed->getHeight());
        if (argc > 1)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::File f (argv[1]); f.deleteFile();
            juce::FileOutputStream out (f);
            juce::PNGImageFormat().writeImageToStream (img, out);
        }
    }
    std::printf (fails ? "\n%d PRUEBAS FALLARON\n" : "\nTODAS LAS PRUEBAS DEL PROCESADOR PASARON\n", fails);
    return fails ? 1 : 0;
}
