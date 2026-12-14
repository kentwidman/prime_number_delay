#include "PluginEditor.h"

namespace
{
constexpr int stripW = 96, globalW = 120, headerH = 36, knobH = 66;
const juce::Colour bg { 0xff1d1f22 }, panel { 0xff26292d }, accent { 0xffe0a040 };
} // namespace

PrimeDelayEditor::PrimeDelayEditor (PrimeDelayProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    getLookAndFeel().setColour (juce::Slider::rotarySliderFillColourId, accent);
    getLookAndFeel().setColour (juce::Slider::thumbColourId, accent);

    for (int i = 0; i < PrimeDelayProcessor::numVoices; ++i)
    {
        auto& s = strips[(size_t) i];
        auto id = [i] (const char* n) { return PrimeDelayProcessor::pid (n, i); };

        s.title.setText ("Delay " + juce::String (i + 1), juce::dontSendNotification);
        s.title.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (s.title);

        s.type.addItemList ({ "Digital", "BBD", "Tape" }, 1); // items before attachment
        for (auto* c : std::initializer_list<juce::Component*> { &s.on, &s.pp, &s.type })
            addAndMakeVisible (c);
        s.onAtt = std::make_unique<ButtonAtt> (proc.apvts, id ("on"), s.on);
        s.ppAtt = std::make_unique<ButtonAtt> (proc.apvts, id ("pp"), s.pp);
        s.typeAtt = std::make_unique<ComboAtt> (proc.apvts, id ("type"), s.type);

        setupKnob (s.time, id ("time"), "Time");
        setupKnob (s.fb, id ("fb"), "Feedback");
        setupKnob (s.level, id ("level"), "Level");
        setupKnob (s.pan, id ("pan"), "Pan");
        setupKnob (s.tone, id ("tone"), "Tone");
        setupKnob (s.mod, id ("mod"), "Mod/Wow");
        setupKnob (s.drive, id ("drive"), "Drive");

        s.lastTime = (int) s.time.slider.getValue();
        s.time.slider.onValueChange = [this, i] { onTimeChanged (i); };
    }

    setupKnob (mix, "mix", "Mix");
    setupKnob (out, "out", "Output");
    setupKnob (scMin, "scMin", "Scatter Min");
    setupKnob (scMax, "scMax", "Scatter Max");
    scatterButton.onClick = [this] { scatter(); };
    addAndMakeVisible (scatterButton);

    setSize (PrimeDelayProcessor::numVoices * stripW + globalW, headerH + 56 + 7 * knobH + 30);
}

void PrimeDelayEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<SliderAtt> (proc.apvts, paramId, k.slider);
}

// Keep every delay on its own prime: if the new time is taken, skip to the next free one in the turn direction.
void PrimeDelayEditor::onTimeChanged (int voice)
{
    auto& s = strips[(size_t) voice];
    const int idx = (int) s.time.slider.getValue();
    // Only user edits get bumped; presets, Scatter and automation update one voice at a time and collide transiently.
    if (scattering || ! s.time.slider.isMouseOverOrDragging (true)) { s.lastTime = idx; return; }

    std::vector<int> others;
    for (int j = 0; j < PrimeDelayProcessor::numVoices; ++j)
        if (j != voice) others.push_back ((int) strips[(size_t) j].time.slider.getValue());

    const int free = primes::nextFree (idx, idx >= s.lastTime ? 1 : -1, others);
    s.lastTime = free;
    if (free != idx)
        s.time.slider.setValue (free, juce::sendNotificationSync);
}

void PrimeDelayEditor::scatter()
{
    const auto picks = primes::scatter ((int) scMin.slider.getValue(), (int) scMax.slider.getValue(), rng);
    scattering = true; // intermediate states may collide with old times; don't bump them
    for (int i = 0; i < PrimeDelayProcessor::numVoices; ++i)
        proc.setParam (PrimeDelayProcessor::pid ("time", i), (float) picks[(size_t) i]);
    scattering = false;
}

void PrimeDelayEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    for (int i = 0; i < PrimeDelayProcessor::numVoices; ++i)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (juce::Rectangle<int> (i * stripW, headerH, stripW, getHeight() - headerH).reduced (3).toFloat(), 6.0f);
    }
    g.setColour (accent);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("PRIME DELAY", getLocalBounds().removeFromTop (headerH).reduced (10, 0), juce::Justification::centredLeft);
}

void PrimeDelayEditor::resized()
{
    auto placeKnob = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (14));
        k.slider.setBounds (r);
    };

    for (int i = 0; i < PrimeDelayProcessor::numVoices; ++i)
    {
        auto& s = strips[(size_t) i];
        auto col = juce::Rectangle<int> (i * stripW, headerH, stripW, getHeight() - headerH).reduced (6);
        s.title.setBounds (col.removeFromTop (18));
        s.on.setBounds (col.removeFromTop (20));
        s.type.setBounds (col.removeFromTop (22).reduced (0, 1));
        for (auto* k : s.knobs())
            placeKnob (*k, col.removeFromTop (knobH));
        s.pp.setBounds (col.removeFromTop (24));
    }

    auto g = juce::Rectangle<int> (PrimeDelayProcessor::numVoices * stripW, headerH, globalW, getHeight() - headerH).reduced (8);
    for (auto* k : { &mix, &out })
        placeKnob (*k, g.removeFromTop (knobH));
    g.removeFromTop (20);
    for (auto* k : { &scMin, &scMax })
        placeKnob (*k, g.removeFromTop (knobH));
    scatterButton.setBounds (g.removeFromTop (30));
}
