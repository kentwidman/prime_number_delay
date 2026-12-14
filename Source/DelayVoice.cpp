#include "DelayVoice.h"

namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;
constexpr float bbdStages = 8192.0f; // two cascaded 4096-stage chips

// Saturation with unity small-signal gain, so the feedback knob stays calibrated; bounded at 1/g.
inline float sat (float x, float g) noexcept { return std::tanh (g * x) / g; }

// Clean below 0.9, soft knee above, never exceeds 1.0: keeps digital feedback >100% bounded.
inline float softClip (float x) noexcept
{
    const float a = std::abs (x);
    if (a < 0.9f) return x;
    return std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f), x);
}
} // namespace

void DelayVoice::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    const int size = juce::nextPowerOfTwo ((int) (sr * 2.1) + 8); // 1999 ms + modulation headroom
    bufL.assign ((size_t) size, 0.0f);
    bufR.assign ((size_t) size, 0.0f);
    mask = size - 1;

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlockSize, 2 };
    toneLP.prepare (spec);
    toneLP.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    tapeHP.prepare (spec);
    tapeHP.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    tapeHP.setCutoffFrequency (45.0f);

    for (auto* s : { &gate, &level, &fb, &gainL, &gainR })
        s->reset (sr, 0.02);
    xfadeInc = 1.0f / (0.03f * (float) sr);

    reset();
}

void DelayVoice::reset()
{
    std::fill (bufL.begin(), bufL.end(), 0.0f);
    std::fill (bufR.begin(), bufR.end(), 0.0f);
    writeIdx = 0;
    toneLP.reset();
    tapeHP.reset();
    targetDelay = delay = oldDelay = params.timeMs * 0.001f * (float) sr;
    xfade = 1.0f;
    heldL = heldR = clockPhase = 0.0f;
}

void DelayVoice::setParams (const VoiceParams& p)
{
    const bool typeChanged = p.type != params.type;
    params = p;

    gate.setTargetValue (p.on ? 1.0f : 0.0f);
    level.setTargetValue (p.on ? p.level : 0.0f);
    fb.setTargetValue (p.feedback);

    if (p.pingPong) // balance: keep both sides, attenuate the far one
    {
        gainL.setTargetValue (juce::jmin (1.0f, 1.0f - p.pan));
        gainR.setTargetValue (juce::jmin (1.0f, 1.0f + p.pan));
    }
    else // equal-power pan of the mono delay
    {
        const float angle = (p.pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        gainL.setTargetValue (std::cos (angle));
        gainR.setTargetValue (std::sin (angle));
    }

    targetDelay = p.timeMs * 0.001f * (float) sr;

    if (p.type == DelayType::Digital)
    {
        // Digital jumps to the new time with a 30 ms crossfade; retarget once the current fade finishes.
        if (typeChanged) xfade = 1.0f;
        if (xfade >= 1.0f && std::abs (targetDelay - delay) > 0.5f)
        {
            oldDelay = delay;
            delay = targetDelay;
            xfade = 0.0f;
        }
    }
    else
    {
        xfade = 1.0f;
        const float tau = p.type == DelayType::Tape ? 0.25f : 0.12f; // pitch-glide time constant
        glide = 1.0f - std::exp (-1.0f / (tau * (float) sr));
    }

    // BBD bandwidth follows its clock: longer delay -> slower clock -> darker and grittier.
    float cutoff = p.toneHz;
    clockHz = 0.0f;
    if (p.type == DelayType::BBD)
    {
        clockHz = bbdStages / (2.0f * juce::jmax (delay, 1.0f) / (float) sr);
        cutoff = juce::jmin (cutoff, 0.45f * clockHz);
    }
    toneLP.setCutoffFrequency (juce::jlimit (20.0f, 0.45f * (float) sr, cutoff));
}

float DelayVoice::read (const std::vector<float>& buf, float d) const noexcept
{
    // 4-point Hermite interpolation; d >= 3 so every tap is already written.
    const float pos = (float) writeIdx - d + (float) (mask + 1);
    const int i1 = (int) pos;
    const float f = pos - (float) i1;
    const float y0 = buf[(size_t) ((i1 - 1) & mask)], y1 = buf[(size_t) (i1 & mask)];
    const float y2 = buf[(size_t) ((i1 + 1) & mask)], y3 = buf[(size_t) ((i1 + 2) & mask)];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

void DelayVoice::process (float in, float& outL, float& outR) noexcept
{
    const auto type = params.type;
    const bool pp = params.pingPong;
    const float fsr = (float) sr;

    if (type != DelayType::Digital)
        delay += (targetDelay - delay) * glide;

    // Modulation in samples: tape = wow + flutter, BBD = slow chorus sweep, digital = none.
    float m = 0.0f;
    if (type == DelayType::Tape)
    {
        wowPhase += 0.7f / fsr;     wowPhase -= (float) (int) wowPhase;
        flutterPhase += 7.0f / fsr; flutterPhase -= (float) (int) flutterPhase;
        m = params.mod * fsr * (0.0015f * std::sin (twoPi * wowPhase) + 0.00015f * std::sin (twoPi * flutterPhase));
    }
    else if (type == DelayType::BBD)
    {
        chorusPhase += 0.5f / fsr; chorusPhase -= (float) (int) chorusPhase;
        m = params.mod * fsr * 0.0025f * std::sin (twoPi * chorusPhase);
    }

    const float maxD = (float) (mask - 4);
    const float d = juce::jlimit (3.0f, maxD, delay + m);
    float wetL = read (bufL, d);
    float wetR = pp ? read (bufR, d) : 0.0f;

    if (xfade < 1.0f)
    {
        const float od = juce::jlimit (3.0f, maxD, oldDelay);
        wetL = wetL * xfade + read (bufL, od) * (1.0f - xfade);
        if (pp) wetR = wetR * xfade + read (bufR, od) * (1.0f - xfade);
        xfade = juce::jmin (1.0f, xfade + xfadeInc);
    }

    wetL = toneLP.processSample (0, wetL);
    if (pp) wetR = toneLP.processSample (1, wetR);
    if (type == DelayType::Tape)
    {
        wetL = tapeHP.processSample (0, wetL);
        if (pp) wetR = tapeHP.processSample (1, wetR);
    }

    const float f = fb.getNextValue();
    const float x = in * gate.getNextValue();
    float wL = pp ? x + wetR * f : x + wetL * f; // ping-pong: input enters left, feedback crosses sides
    float wR = pp ? wetL * f : 0.0f;

    switch (type)
    {
        case DelayType::Digital:
            wL = softClip (wL);
            wR = softClip (wR);
            break;
        case DelayType::BBD:
        {
            const float g = 1.0f + params.drive * 4.0f;
            wL = sat (wL, g);
            wR = sat (wR, g);
            // Zero-order hold at the BBD clock rate: aliasing grit at long delays.
            clockPhase += clockHz / fsr;
            if (clockPhase >= 1.0f || clockHz >= fsr)
            {
                clockPhase -= (float) (int) clockPhase;
                heldL = wL;
                heldR = wR;
            }
            wL = heldL + (noise.nextFloat() - 0.5f) * 2.0e-4f;
            wR = heldR;
            break;
        }
        case DelayType::Tape:
        {
            const float g = 1.0f + params.drive * 6.0f;
            wL = sat (wL, g);
            wR = sat (wR, g);
            break;
        }
    }

    bufL[(size_t) writeIdx] = wL;
    bufR[(size_t) writeIdx] = wR;
    writeIdx = (writeIdx + 1) & mask;

    const float lv = level.getNextValue();
    const float gl = gainL.getNextValue(), gr = gainR.getNextValue();
    outL = wetL * lv * gl;
    outR = (pp ? wetR : wetL) * lv * gr;
}
