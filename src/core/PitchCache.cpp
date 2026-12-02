#include "PitchCache.h"
#include <signalsmith-stretch/signalsmith-stretch.h>

PitchCache::PitchCache()
{
    for (auto& r : ready) r.store (nullptr);
    queued.fill (false);
    worker = std::thread ([this] { run(); });
}

PitchCache::~PitchCache()
{
    {
        std::lock_guard<std::mutex> l (mutex);
        quit = true;
    }
    cv.notify_all();
    worker.join();
}

void PitchCache::setSource (std::shared_ptr<const juce::AudioBuffer<float>> src, double sr)
{
    std::lock_guard<std::mutex> l (mutex);
    for (auto& r : ready) r.store (nullptr);
    queued.fill (false);
    queue.clear();
    const auto now = juce::Time::getMillisecondCounter();
    if (current) { current->retiredAtMs = now; retired.push_back (current); }
    // The audio thread may still hold a pointer from the last block; keep old data for 2 s.
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [now] (auto& g) { return now - g->retiredAtMs > 2000; }), retired.end());
    current = std::make_shared<Generation>();
    current->source = std::move (src);
    current->sampleRate = sr;
    current->rendered.resize (ready.size());
    if (current->source) ready[(size_t) slot (0)].store (current->source.get());
}

void PitchCache::request (int semi)
{
    if (semi < kMinSemi || semi > kMaxSemi || semi == 0) return;
    {
        std::lock_guard<std::mutex> l (mutex);
        if (! current || ! current->source || queued[(size_t) slot (semi)]) return;
        queued[(size_t) slot (semi)] = true;
        queue.push_back (semi);
    }
    cv.notify_all();
}

const juce::AudioBuffer<float>* PitchCache::get (int semi) const
{
    if (semi < kMinSemi || semi > kMaxSemi) return nullptr;
    return ready[(size_t) slot (semi)].load (std::memory_order_acquire);
}

void PitchCache::waitIdle()
{
    std::unique_lock<std::mutex> l (mutex);
    idleCv.wait (l, [this] { return queue.empty() && ! busy; });
}

void PitchCache::run()
{
    for (;;)
    {
        int semi = 0;
        std::shared_ptr<Generation> gen;
        {
            std::unique_lock<std::mutex> l (mutex);
            cv.wait (l, [this] { return quit || ! queue.empty(); });
            if (quit) return;
            semi = queue.front();
            queue.pop_front();
            gen = current;
            busy = true;
        }

        auto out = std::make_unique<juce::AudioBuffer<float>>();
        const auto& src = *gen->source;
        const int ch = src.getNumChannels(), n = src.getNumSamples();
        out->setSize (ch, n);
        signalsmith::stretch::SignalsmithStretch<float> stretch;
        stretch.presetDefault (ch, (float) gen->sampleRate);
        stretch.setTransposeSemitones ((float) semi);
        if (! stretch.exact (src.getArrayOfReadPointers(), n, out->getArrayOfWritePointers(), n))
        {
            // Too short for the stretcher: fall back to a resampled copy of the right length.
            out->clear();
            const double ratio = std::pow (2.0, semi / 12.0);
            for (int c = 0; c < ch; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const double p = std::fmod (i * ratio, (double) n);
                    out->setSample (c, i, src.getSample (c, (int) p));
                }
        }

        {
            std::lock_guard<std::mutex> l (mutex);
            if (gen == current)
            {
                ready[(size_t) slot (semi)].store (out.get(), std::memory_order_release);
                gen->rendered[(size_t) slot (semi)] = std::move (out);
            }
            busy = false;
        }
        idleCv.notify_all();
    }
}
