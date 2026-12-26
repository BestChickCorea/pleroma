/* SPDX-License-Identifier: MPL-2.0 */
/* The firmware's engine in a DAW. Its blocks of 128 frames at the FM-1's rate are made as they are needed, whatever the
 * host's buffer and rate, so the same notes give the same sound at any buffer size.
 *
 * TIME  An engine block takes in the notes of the 2.9 ms before it. Steps on the song's beats are shifted by as much, so a key
 *       on the beat is there when its step comes. What that and the resampler cost is told to the host as latency (4 ms). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Resampler.h"
extern "C" {
#include "pl_engine.h"
}
extern const char* const PL_KEYS[P_N];

class PleromaProcessor : public juce::AudioProcessor
{
public:
    PleromaProcessor();

    void prepareToPlay (double rate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override { silence = true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Pleroma"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return (int) PL_NSCENES; }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /* ---- for the window ---- */
    juce::AudioParameterInt& param (int id) const { return *params[(size_t) id]; }
    scene_t scene() const;                               // as the parameters have it now
    void loadScene (const scene_t&, const juce::String& name);
    void loadFactory (int);
    juce::String sceneName;                              // (the message thread's)
    std::unique_ptr<juce::XmlElement> toXml() const;
    bool fromXml (const juce::XmlElement&);
    juce::uint32 waves (int word) const { return lit[(size_t) word].load(); }
    void setWaves (int word, juce::uint32 v) { lit[(size_t) word] = v; wavesMoved = true; }
    juce::AudioParameterBool *latch, *sync;
    juce::AudioParameterInt* tune;
    std::atomic<bool> silence { false }, newLoop { false };
    std::atomic<int> theme { 0 };
    std::atomic<float> cx { 128 }, cy { 128 }, reach { 0 }, peak { 0 }, squeeze { 1 }, held { 1 }, tempo { 120 };
    std::atomic<int> notes { 0 }, chordAt { -1 }, home { 48 }, minor { 0 };
    std::atomic<bool> hostRuns { false };
    std::array<std::atomic<juce::uint32>, PL_CORPUS> hits {};        // how often each of the 256 was played

    static constexpr int lookahead = Resampler::half, shift = lookahead + (int) PL_BLOCK;

private:
    struct Event { juce::int64 at; juce::uint8 b[3]; };          // at: the host's sample
    void engineBlock();
    void apply (const Event&);
    void takeParameters();

    std::array<juce::AudioParameterInt*, P_N> params {};
    std::array<std::atomic<juce::uint32>, PL_WAVES / 32> lit {};
    std::atomic<bool> wavesMoved { true };
    int program = 0;

    std::unique_ptr<pl_mem_t> mem = std::make_unique<pl_mem_t>();
    std::unique_ptr<pl_t> eng = std::make_unique<pl_t>();
    juce::uint32 seen = 0;
    Resampler down;
    std::array<std::vector<float>, 2> ring;              // the engine's sound, two copies side by side
    static constexpr int ringSize = 1024;
    juce::int64 made = 0, hostNow = 0;                   // engine frames made; host samples given
    double rate = 44100.0;
    std::vector<Event> events;                           // waiting, in order
    size_t taken = 0;
    double songBeat = 0, songBpm = 120;                  // the host's place at hostNow
    bool songRuns = false, songKnown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PleromaProcessor)
};
