#pragma once
#include "PluginProcessor.h"

class PrimeDelayEditor : public juce::AudioProcessorEditor
{
public:
    explicit PrimeDelayEditor (PrimeDelayProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };

    struct Strip
    {
        juce::Label title;
        juce::ToggleButton on { "On" }, pp { "Ping-Pong" };
        juce::ComboBox type;
        Knob time, fb, level, pan, tone, mod, drive;
        std::unique_ptr<ButtonAtt> onAtt, ppAtt;
        std::unique_ptr<ComboAtt> typeAtt;
        int lastTime = 0;
        std::array<Knob*, 7> knobs() { return { &time, &fb, &level, &pan, &tone, &mod, &drive }; }
    };

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text);
    void onTimeChanged (int voice);
    void scatter();

    PrimeDelayProcessor& proc;
    std::array<Strip, PrimeDelayProcessor::numVoices> strips;
    Knob mix, out, scMin, scMax;
    juce::TextButton scatterButton { "Scatter" };
    bool scattering = false;
    std::mt19937 rng { std::random_device {}() };
};
