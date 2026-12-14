#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

enum class DelayType { Digital = 0, BBD, Tape };

struct VoiceParams
{
    bool on = true;
    DelayType type = DelayType::Digital;
    float timeMs = 100.0f;
    float feedback = 0.3f; // 0..1.1
    float level = 0.7f;    // 0..1
    float pan = 0.0f;      // -1..1
    float toneHz = 12000.0f;
    float mod = 0.0f;      // 0..1
    float drive = 0.0f;    // 0..1
    bool pingPong = false;
};

// One delay line with its own feedback loop and type-specific colour.
// Mono in, stereo out. Call setParams once per block, then process per sample.
class DelayVoice
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const VoiceParams& p);
    void process (float in, float& outL, float& outR) noexcept;

private:
    float read (const std::vector<float>& buf, float delaySamples) const noexcept;

    double sr = 48000.0;
    std::vector<float> bufL, bufR;
    int mask = 0, writeIdx = 0;

    VoiceParams params;
    float targetDelay = 4800.0f, delay = 4800.0f, oldDelay = 4800.0f;
    float xfade = 1.0f, xfadeInc = 0.0f, glide = 0.0f;
    float wowPhase = 0.0f, flutterPhase = 0.0f, chorusPhase = 0.0f;
    float clockPhase = 0.0f, clockHz = 0.0f, heldL = 0.0f, heldR = 0.0f;

    juce::SmoothedValue<float> gate, level, fb, gainL, gainR;
    juce::dsp::StateVariableTPTFilter<float> toneLP, tapeHP;
    juce::Random noise;
};
