#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr std::array<int, primes::numVoices> defaultMs { 23, 41, 67, 97, 131, 181 };
constexpr std::array<float, primes::numVoices> defaultPan { -0.8f, 0.8f, -0.45f, 0.45f, -0.15f, 0.15f };

struct Preset
{
    const char* name;
    std::array<int, primes::numVoices> ms;   // must all be prime
    std::array<int, primes::numVoices> type; // 0 Digital, 1 BBD, 2 Tape
    std::array<bool, primes::numVoices> on, pp;
    float fb, level, tone, mod, drive;
};

constexpr std::array<Preset, 4> presets { {
    { "Albini Room",  { 11, 17, 23, 31, 41, 53 },        { 2, 0, 2, 0, 2, 0 }, { 1, 1, 1, 1, 1, 1 }, { 0, 0, 0, 0, 0, 0 }, 0.15f, 0.5f, 8000.0f, 0.1f, 0.2f },
    { "Tape Slap",    { 101, 127, 163, 191, 223, 257 },  { 2, 2, 2, 2, 2, 2 }, { 1, 1, 1, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 }, 0.2f, 0.6f, 6000.0f, 0.3f, 0.4f },
    { "BBD Wash",     { 307, 431, 563, 701, 887, 1103 }, { 1, 1, 1, 1, 1, 1 }, { 1, 1, 1, 1, 1, 1 }, { 1, 0, 1, 0, 1, 0 }, 0.55f, 0.45f, 12000.0f, 0.5f, 0.3f },
    { "Prime Scatter",{ 23, 59, 107, 229, 421, 797 },    { 0, 2, 1, 0, 2, 1 }, { 1, 1, 1, 1, 1, 1 }, { 0, 0, 0, 1, 0, 1 }, 0.35f, 0.5f, 10000.0f, 0.25f, 0.2f },
} };

static_assert ([]
{
    for (auto ms : defaultMs) if (! primes::isPrime (ms)) return false;
    for (auto& p : presets) for (auto ms : p.ms) if (! primes::isPrime (ms)) return false;
    return true;
}(), "every default/preset delay time must be prime");

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto msRange = [] (float lo, float hi) { NormalisableRange<float> r (lo, hi, 1.0f); r.setSkewForCentre (200.0f); return r; };

    for (int i = 0; i < primes::numVoices; ++i)
    {
        auto id = [i] (const char* n) { return ParameterID { PrimeDelayProcessor::pid (n, i), 1 }; };
        const String n = "D" + String (i + 1) + " ";

        auto timeAttr = AudioParameterIntAttributes()
            .withStringFromValueFunction ([] (int v, int) { return String (primes::table[(size_t) v]) + " ms"; })
            .withValueFromStringFunction ([] (const String& s) { return primes::indexAtOrAbove (s.getIntValue()); });

        NormalisableRange<float> toneRange (500.0f, 20000.0f);
        toneRange.setSkewForCentre (4000.0f);

        layout.add (std::make_unique<AudioParameterBool>  (id ("on"), n + "On", true),
                    std::make_unique<AudioParameterChoice>(id ("type"), n + "Type", StringArray { "Digital", "BBD", "Tape" }, 0),
                    std::make_unique<AudioParameterInt>   (id ("time"), n + "Time", 0, primes::numPrimes - 1,
                                                           primes::indexAtOrAbove (defaultMs[(size_t) i]), timeAttr),
                    std::make_unique<AudioParameterFloat> (id ("fb"), n + "Feedback", NormalisableRange<float> (0.0f, 1.1f), 0.25f),
                    std::make_unique<AudioParameterFloat> (id ("level"), n + "Level", NormalisableRange<float> (0.0f, 1.0f), 0.5f),
                    std::make_unique<AudioParameterFloat> (id ("pan"), n + "Pan", NormalisableRange<float> (-1.0f, 1.0f), defaultPan[(size_t) i]),
                    std::make_unique<AudioParameterFloat> (id ("tone"), n + "Tone", toneRange, 12000.0f, AudioParameterFloatAttributes().withLabel ("Hz")),
                    std::make_unique<AudioParameterFloat> (id ("mod"), n + "Mod", NormalisableRange<float> (0.0f, 1.0f), 0.2f),
                    std::make_unique<AudioParameterFloat> (id ("drive"), n + "Drive", NormalisableRange<float> (0.0f, 1.0f), 0.2f),
                    std::make_unique<AudioParameterBool>  (id ("pp"), n + "Ping-Pong", false));
    }

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f),
                std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")),
                std::make_unique<AudioParameterFloat> (ParameterID { "scMin", 1 }, "Scatter Min", msRange (2.0f, 1999.0f), 20.0f,
                                                       AudioParameterFloatAttributes().withLabel ("ms")),
                std::make_unique<AudioParameterFloat> (ParameterID { "scMax", 1 }, "Scatter Max", msRange (2.0f, 1999.0f), 400.0f,
                                                       AudioParameterFloatAttributes().withLabel ("ms")));
    return layout;
}
} // namespace

PrimeDelayProcessor::PrimeDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < numVoices; ++i)
    {
        auto get = [&] (const char* n) { return apvts.getRawParameterValue (pid (n, i)); };
        refs[(size_t) i] = { get ("on"), get ("type"), get ("time"), get ("fb"), get ("level"),
                             get ("pan"), get ("tone"), get ("mod"), get ("drive"), get ("pp") };
    }
    mixRef = apvts.getRawParameterValue ("mix");
    outRef = apvts.getRawParameterValue ("out");
}

bool PrimeDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void PrimeDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (size_t i = 0; i < voices.size(); ++i)
    {
        voices[i].setParams ({ .timeMs = (float) primes::table[(size_t) refs[i].time->load()] }); // start at the right time
        voices[i].prepare (sampleRate, samplesPerBlock);
    }
    mix.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    mix.setCurrentAndTargetValue (mixRef->load());
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outRef->load()));
}

void PrimeDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int n = buffer.getNumSamples();

    for (size_t i = 0; i < voices.size(); ++i)
    {
        const auto& r = refs[i];
        VoiceParams p;
        p.on = r.on->load() > 0.5f;
        p.type = (DelayType) (int) r.type->load();
        p.timeMs = (float) primes::table[(size_t) juce::jlimit (0, primes::numPrimes - 1, (int) r.time->load())];
        p.feedback = r.fb->load();
        p.level = r.level->load();
        p.pan = r.pan->load();
        p.toneHz = r.tone->load();
        p.mod = r.mod->load();
        p.drive = r.drive->load();
        p.pingPong = r.pp->load() > 0.5f;
        voices[i].setParams (p);
    }
    mix.setTargetValue (mixRef->load());
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outRef->load()));

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    const bool stereoIn = numIn > 1;

    for (int s = 0; s < n; ++s)
    {
        const float dryL = L[s];
        const float dryR = stereoIn ? R[s] : L[s];
        const float in = 0.5f * (dryL + dryR);

        float wetL = 0.0f, wetR = 0.0f;
        for (auto& v : voices)
        {
            float vl, vr;
            v.process (in, vl, vr);
            wetL += vl;
            wetR += vr;
        }

        const float m = mix.getNextValue(), g = outGain.getNextValue();
        L[s] = (dryL * (1.0f - m) + wetL * m) * g;
        R[s] = (dryR * (1.0f - m) + wetR * m) * g;
    }
}

int PrimeDelayProcessor::getNumPrograms() { return (int) presets.size(); }

const juce::String PrimeDelayProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? presets[(size_t) index].name : "";
}

void PrimeDelayProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    currentProgram = index;
    const auto& p = presets[(size_t) index];
    for (int i = 0; i < numVoices; ++i)
    {
        const auto v = (size_t) i;
        setParam (pid ("on", i), p.on[v] ? 1.0f : 0.0f);
        setParam (pid ("type", i), (float) p.type[v]);
        setParam (pid ("time", i), (float) primes::indexAtOrAbove (p.ms[v]));
        setParam (pid ("fb", i), p.fb);
        setParam (pid ("level", i), p.level);
        setParam (pid ("pan", i), defaultPan[v]);
        setParam (pid ("tone", i), p.tone);
        setParam (pid ("mod", i), p.mod);
        setParam (pid ("drive", i), p.drive);
        setParam (pid ("pp", i), p.pp[v] ? 1.0f : 0.0f);
    }
}

void PrimeDelayProcessor::setParam (const juce::String& id, float plainValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

void PrimeDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PrimeDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PrimeDelayProcessor::createEditor() { return new PrimeDelayEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrimeDelayProcessor(); }
