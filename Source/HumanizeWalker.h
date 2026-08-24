#pragma once

#include <juce_core/juce_core.h>

// Glat, langsomt varierende (filtreret random-walk) modulation - IKKE hvid
// støj. Hver harmonistemme har sin egen instans, seedet forskelligt, så de
// vandrer lidt forskelligt fra hinanden (giver "separate musikere"-følelsen
// i stedet for "én stemme kopieret tre gange").
class HumanizeWalker
{
public:
    void prepare(double sampleRateIn, int seed)
    {
        sampleRate = sampleRateIn;
        random = juce::Random(seed);
        pitchVal = 0.0f; pitchTarget = 0.0f; pitchCounter = 0;
        timeVal = 0.0f; timeTarget = 0.0f; timeCounter = 0;
        ampVal = 0.0f; ampTarget = 0.0f; ampCounter = 0;
    }

    struct Values { float pitchCents, timeMs, ampMod; };

    Values tick(float amount)
    {
        Values v;
        v.pitchCents = step(pitchVal, pitchTarget, pitchCounter, amount, 15.0f) * amount;   // op til +-15 cent
        v.timeMs = step(timeVal, timeTarget, timeCounter, amount, 8.0f) * amount;            // op til +-8ms
        v.ampMod = step(ampVal, ampTarget, ampCounter, amount, 0.15f) * amount;               // op til +-15%
        return v;
    }

private:
    float step(float& val, float& target, int& counter, float amount, float range)
    {
        if (--counter <= 0)
        {
            target = (random.nextFloat() * 2.0f - 1.0f) * range;
            float ms = juce::jmap(random.nextFloat(), 300.0f, 900.0f);
            counter = juce::jmax(1, (int) (ms * 0.001 * sampleRate));
        }
        // The old fixed coefficients reached a new random target in only a
        // few milliseconds.  That produced abrupt pitch/delay jumps which
        // could be heard as a sharp saw-like artefact.  Use a sample-rate
        // independent one-pole response measured in milliseconds instead.
        const float responseMs = juce::jmap(juce::jlimit(0.0f, 1.0f, amount),
            0.0f, 1.0f, 500.0f, 120.0f);
        const float smoothing = 1.0f - std::exp(-1.0f / (float) (sampleRate * responseMs * 0.001));
        val += (target - val) * smoothing;
        return val;
    }

    juce::Random random;
    double sampleRate = 44100.0;
    float pitchVal, pitchTarget; int pitchCounter;
    float timeVal, timeTarget; int timeCounter;
    float ampVal, ampTarget; int ampCounter;
};
