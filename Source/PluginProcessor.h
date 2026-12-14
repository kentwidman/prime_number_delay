#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DelayVoice.h"
#include "Primes.h"

class PrimeDelayProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numVoices = primes::numVoices;
    static juce::String pid (const char* name, int voice) { return name + juce::String (voice + 1); }

    PrimeDelayProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Prime Delay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Sets a parameter from the UI/presets as a host-visible gesture.
    void setParam (const juce::String& id, float plainValue);

    juce::AudioProcessorValueTreeState apvts;

private:
    struct VoiceRefs { std::atomic<float> *on, *type, *time, *fb, *level, *pan, *tone, *mod, *drive, *pp; };
    std::array<VoiceRefs, numVoices> refs {};
    std::atomic<float> *mixRef = nullptr, *outRef = nullptr;
    std::array<DelayVoice, numVoices> voices;
    juce::SmoothedValue<float> mix, outGain;
    int currentProgram = 0;
};
