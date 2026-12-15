#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>
#include "Dsp.h"

constexpr int kNumSlots = 8;

struct SlotState
{
    int type = r44::Empty;
    bool on = true;
    std::array<float, r44::kNumKnobs> knobs {};
};

inline juce::String typeId (int s)        { return "s" + juce::String (s) + "_type"; }
inline juce::String onId (int s)          { return "s" + juce::String (s) + "_on"; }
inline juce::String knobId (int s, int k) { return "s" + juce::String (s) + "_k" + juce::String (k); }

class Rack44Processor : public juce::AudioProcessor
{
public:
    Rack44Processor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Rack 44"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Operaciones del rack (llamar solo desde la interfaz)
    std::vector<SlotState> readRack() const;
    void writeRack (const std::vector<SlotState>&);
    void insertModule (int type, int index);
    void moveModule (int from, int to);
    void removeModule (int index);
    void loadChain (const std::vector<int>& types);

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>, kNumSlots> gainReduction {};
    std::array<std::atomic<float>, kNumSlots> slotLevel {};
    std::atomic<float> peakLeft { 0.0f }, peakRight { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParam (const juce::String& id, float normalised);

    struct SlotRefs
    {
        std::atomic<float>* type = nullptr;
        std::atomic<float>* on = nullptr;
        std::array<std::atomic<float>*, r44::kNumKnobs> knobs {};
    };
    std::array<SlotRefs, kNumSlots> refs;
    std::array<r44::Module, kNumSlots> modules;
    std::array<int, kNumSlots> lastType {};
    std::atomic<float>* outputDb = nullptr;
    float lastGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Rack44Processor)
};
