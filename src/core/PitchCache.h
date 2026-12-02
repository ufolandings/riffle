#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// Whole-loop pitch-shifted copies (same length as the source) rendered on a worker thread.
// get() is lock-free and safe to call from the audio thread.
class PitchCache
{
public:
    static constexpr int kMinSemi = -36, kMaxSemi = 36;

    PitchCache();
    ~PitchCache();

    void setSource (std::shared_ptr<const juce::AudioBuffer<float>>, double sampleRate);
    void request (int semitones);
    const juce::AudioBuffer<float>* get (int semitones) const;
    void waitIdle();

private:
    struct Generation
    {
        std::shared_ptr<const juce::AudioBuffer<float>> source;
        double sampleRate = 44100;
        std::vector<std::unique_ptr<juce::AudioBuffer<float>>> rendered;
        uint32_t retiredAtMs = 0;
    };

    void run();
    static int slot (int semi) { return semi - kMinSemi; }

    std::array<std::atomic<const juce::AudioBuffer<float>*>, kMaxSemi - kMinSemi + 1> ready {};
    std::array<bool, kMaxSemi - kMinSemi + 1> queued {};
    std::shared_ptr<Generation> current;
    std::vector<std::shared_ptr<Generation>> retired;
    std::deque<int> queue;
    bool busy = false, quit = false;
    std::mutex mutex;
    std::condition_variable cv, idleCv;
    std::thread worker;
};
