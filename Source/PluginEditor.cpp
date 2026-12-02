#include "PluginEditor.h"

using namespace sub4;

namespace
{
const juce::Colour kBg (0xff0e1219), kPanel (0xff181e29), kPanel2 (0xff1f2633), kInk (0xffe7ebf3),
                   kMuted (0xff8a95a9), kAccent (0xffff7a3d), kLine (0xff2a3242), kTrack (0xff2d3648);
constexpr int kWidth = 1240, kGap = 8, kMargin = 12;
}

Sub4Look::Sub4Look()
{
    setColour (juce::Slider::textBoxTextColourId, kInk);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kMuted);
    setColour (juce::ComboBox::backgroundColourId, kPanel2);
    setColour (juce::ComboBox::textColourId, kInk);
    setColour (juce::ComboBox::outlineColourId, kLine);
    setColour (juce::ComboBox::arrowColourId, kMuted);
    setColour (juce::PopupMenu::backgroundColourId, kPanel);
    setColour (juce::PopupMenu::textColourId, kInk);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff1a0b02));
    setColour (juce::TextButton::buttonColourId, kPanel2);
    setColour (juce::TextButton::textColourOffId, kInk);
    setColour (juce::ToggleButton::textColourId, kInk);
    setColour (juce::ToggleButton::tickColourId, kAccent);
    setColour (juce::ToggleButton::tickDisabledColourId, kMuted);
}

void Sub4Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * .5f - 2.f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.f, a0, a1, true);
    g.setColour (kTrack);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    float zero = 0.f;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0) zero = (float) s.valueToProportionOfLength (0.0);
    const float aZ = a0 + zero * (a1 - a0);
    if (std::abs (ang - aZ) > .01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, r, r, 0.f, juce::jmin (aZ, ang), juce::jmax (aZ, ang), true);
        g.setColour (kAccent);
        g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    juce::Path ptr;
    ptr.addRoundedRectangle (-1.25f, -r + 5.f, 2.5f, r * .5f, 1.f);
    g.setColour (kInk);
    g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

//==============================================================================
int Sub4Editor::Section::rows() const
{
    int r = 1, col = 0;
    for (auto* c : items)
    {
        const int w = c->wide ? 2 : 1;
        if (col + w > cols) { ++r; col = 0; }
        col += w;
    }
    return r;
}

void Sub4Editor::Section::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (kPanel);
    g.fillRoundedRectangle (b, 6.f);
    g.setColour (kLine);
    g.drawRoundedRectangle (b.reduced (.5f), 6.f, 1.f);
    g.setColour (kMuted);
    g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
    g.drawText (title.toUpperCase(), pad + 2, 6, getWidth() - pad * 2, 14, juce::Justification::left);
}

void Sub4Editor::Section::resized()
{
    int col = 0, row = 0;
    for (auto* c : items)
    {
        const int w = c->wide ? 2 : 1;
        if (col + w > cols) { ++row; col = 0; }
        const int x = pad + col * cw, y = head + row * ch;
        c->label.setBounds (x, y, w * cw, 14);
        if (c->slider) c->slider->setBounds (x, y + 14, w * cw, ch - 16);
        else if (c->combo) c->combo->setBounds (x + 4, y + 26, w * cw - 8, 26);
        else c->toggle->setBounds (x + 8, y + 26, w * cw - 16, 26);
        col += w;
    }
}

//==============================================================================
Sub4Editor::Sub4Editor (Sub4Processor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);

    title.setText ("GALVANO SUB4 SYNTH", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (26.f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, kInk);
    canvas.addAndMakeVisible (title);

    canvas.addAndMakeVisible (presetBox);
    canvas.addAndMakeVisible (prev);
    canvas.addAndMakeVisible (next);
    refreshPresetBox();
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    prev.onClick = [this] { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n); presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification); };
    next.onClick = [this] { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % n); presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification); };

    std::vector<std::string> order;
    for (const auto& s : specs())
        if (std::find (order.begin(), order.end(), s.section) == order.end()) order.push_back (s.section);

    for (const auto& name : order)
    {
        auto sec = std::make_unique<Section>();
        sec->title = name;
        for (const auto& s : specs())
        {
            if (name != s.section) continue;
            auto c = std::make_unique<Ctl>();
            c->label.setText (s.name, juce::dontSendNotification);
            c->label.setJustificationType (juce::Justification::centred);
            c->label.setFont (juce::Font (juce::FontOptions (10.f)));
            sec->addAndMakeVisible (c->label);
            if (s.kind == Kind::Choice)
            {
                c->wide = true;
                c->combo = std::make_unique<juce::ComboBox>();
                c->combo->addItemList (juce::StringArray::fromTokens (s.choices, "|", ""), 1);
                sec->addAndMakeVisible (*c->combo);
                c->cA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, s.id, *c->combo);
            }
            else if (s.kind == Kind::Bool)
            {
                c->toggle = std::make_unique<juce::ToggleButton> ("On");
                sec->addAndMakeVisible (*c->toggle);
                c->bA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, s.id, *c->toggle);
            }
            else
            {
                c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow);
                c->slider->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
                c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, Section::cw - 2, 16);
                c->slider->setMouseDragSensitivity (170);
                c->slider->setDoubleClickReturnValue (true, 0.0);
                c->slider->setColour (juce::Slider::textBoxTextColourId, kInk);
                c->slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                c->slider->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
                sec->addAndMakeVisible (*c->slider);
                c->sA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, s.id, *c->slider);
                // doble clic devuelve el valor por defecto del parametro
                if (auto* prm = proc.apvts.getParameter (s.id))
                    c->slider->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
            }
            sec->items.push_back (c.get());
            ctls.push_back (std::move (c));
        }
        const int n = sec->cells();
        sec->cols = n <= 6 ? juce::jmax (2, n) : (n == 9 ? 9 : 6);
        canvas.addAndMakeVisible (*sec);
        sections.push_back (std::move (sec));
    }

    // Disposicion fija sobre un lienzo base; la ventana lo escala.
    int x = kMargin, y = headerH, rowH = 0;
    for (auto& sc : sections)
    {
        const int w = sc->wantedWidth(), h = sc->wantedHeight();
        if (x + w > kWidth - kMargin) { x = kMargin; y += rowH + kGap; rowH = 0; }
        sc->setBounds (x, y, w, h);
        x += w + kGap; rowH = juce::jmax (rowH, h);
    }
    baseW = kWidth; baseH = y + rowH + kMargin;
    title.setBounds (kMargin, 10, 420, 34);
    prev.setBounds (baseW - kMargin - 290, 14, 30, 28);
    presetBox.setBounds (baseW - kMargin - 256, 14, 220, 28);
    next.setBounds (baseW - kMargin - 30, 14, 30, 28);

    setResizable (true, true);
    setResizeLimits (baseW / 2, baseH / 2, baseW * 3 / 2, baseH * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize ((int) (baseW * .85), (int) (baseH * .85));
}

Sub4Editor::~Sub4Editor() { setLookAndFeel (nullptr); }

void Sub4Editor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void Sub4Editor::Canvas::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kAccent);
    g.fillRect (kMargin, 56, 48, 3);
}

void Sub4Editor::paint (juce::Graphics& g) { g.fillAll (kBg); }

void Sub4Editor::resized()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));
    canvas.setBounds (0, 0, baseW, baseH);
}
