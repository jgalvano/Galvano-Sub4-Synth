#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class Sub4Look : public juce::LookAndFeel_V4
{
public:
    Sub4Look();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class Sub4Editor : public juce::AudioProcessorEditor
{
public:
    explicit Sub4Editor (Sub4Processor&);
    ~Sub4Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Ctl
    {
        juce::Label label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sA;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cA;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bA;
        bool wide = false;
        juce::Component* comp() { return slider ? (juce::Component*) slider.get() : combo ? (juce::Component*) combo.get() : (juce::Component*) toggle.get(); }
    };
    struct Section : juce::Component
    {
        juce::String title; std::vector<Ctl*> items; int cols = 4;
        static constexpr int cw = 64, ch = 78, pad = 8, head = 22;
        int cells() const { int n = 0; for (auto* c : items) n += c->wide ? 2 : 1; return n; }
        int rows() const;
        int wantedWidth() const { return cols * cw + pad * 2; }
        int wantedHeight() const { return rows() * ch + head + pad; }
        void paint (juce::Graphics&) override;
        void resized() override;
    };

    void refreshPresetBox();

    Sub4Processor& proc;
    Sub4Look look;
    struct Canvas : juce::Component { void paint (juce::Graphics&) override; } canvas;
    int baseW = 1240, baseH = 800;
    juce::Label title;
    juce::ComboBox presetBox;
    juce::TextButton prev { "<" }, next { ">" };
    std::vector<std::unique_ptr<Ctl>> ctls;
    std::vector<std::unique_ptr<Section>> sections;
    int headerH = 64;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sub4Editor)
};
