#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

/** Integer delay used to keep a bypassed path aligned with the latency reported
    to the host. Feed it with push() even while the module is active, so that the
    history is already there when the module gets bypassed. */
class BypassDelay
{
public:
    void prepare (int numChannels, int maxDelaySamples)
    {
        numCh = juce::jmax (1, numChannels);
        size = juce::nextPowerOfTwo (juce::jmax (0, maxDelaySamples) + 1);
        data.assign ((size_t) (numCh * size), 0.0f);
        pos = 0;
    }

    /** Records the buffer without changing it. */
    void push (const juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        for (int ch = 0; ch < juce::jmin (numCh, buffer.getNumChannels()); ++ch)
        {
            auto* ring = data.data() + ch * size;
            const auto* in = buffer.getReadPointer (ch);
            for (int i = 0; i < n; ++i)
                ring[(pos + i) & (size - 1)] = in[i];
        }
        pos = (pos + n) & (size - 1);
    }

    /** Records the buffer and replaces it with its delayed version. */
    void process (juce::AudioBuffer<float>& buffer, int delaySamples)
    {
        jassert (juce::isPositiveAndBelow (delaySamples, size));
        const int n = buffer.getNumSamples();
        for (int ch = 0; ch < juce::jmin (numCh, buffer.getNumChannels()); ++ch)
        {
            auto* ring = data.data() + ch * size;
            auto* io = buffer.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                ring[(pos + i) & (size - 1)] = io[i];
                io[i] = ring[(pos + i - delaySamples) & (size - 1)];
            }
        }
        pos = (pos + n) & (size - 1);
    }

private:
    int numCh = 1, size = 1, pos = 0;
    std::vector<float> data { 0.0f };
};
