#include "PluginProcessor.h"
#include "PluginEditor.h"

MirrorAudioProcessor::MirrorAudioProcessor()
    : AudioProcessor(BusesProperties()
                          .withInput("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

MirrorAudioProcessor::~MirrorAudioProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout MirrorAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;

    auto add01 = [&](const char* id, const char* name, float def)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name, Range(0.0f, 1.0f, 0.001f), def));
    };
    auto addBipolar = [&](const char* id, const char* name, float def)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name, Range(-1.0f, 1.0f, 0.001f), def));
    };

    // --- INPUT ---
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "rootNote", 1 }, "Key",
        juce::StringArray{ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "scaleType", 1 }, "Scale",
        juce::StringArray{ "Chromatic", "Major", "Minor" }, 1));

    add01("tracking", "Tracking", 0.5f);
    add01("glide", "Glide", 0.3f);
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ "freeze", 1 }, "Freeze", false));

    // --- MODE (kun Manual/MIDI) ---
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "mode", 1 }, "Mode",
        juce::StringArray{ "Manual", "MIDI" }, 0));

    // --- DRY VOICE ---
    add01("dry", "Dry Level", 0.7f);
    addBipolar("dryPan", "Dry Pan", 0.0f);
    addBipolar("dryFormant", "Dry Formant", 0.0f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "dryPitch", 1 }, "Dry Pitch", Range(-12.0f, 12.0f, 0.01f), 0.0f, "st"));
    add01("dryWidth", "Dry Width", 0.5f);

    // --- HARMONY (4 stemmer) ---
    const int defaultIntervalIdx[kNumHarmonyVoices] = { 3, 7, 13, 14 };
    const float defaultPans[kNumHarmonyVoices] = { -0.25f, 0.3f, -0.45f, 0.5f };
    const bool defaultEnabled[kNumHarmonyVoices] = { true, true, false, false };
    const float defaultLevels[kNumHarmonyVoices] = { 0.75f, 0.65f, 0.55f, 0.45f };
    const float defaultTone[kNumHarmonyVoices] = { 0.05f, 0.12f, 0.18f, 0.25f };
    const float defaultSaturation[kNumHarmonyVoices] = { 0.05f, 0.07f, 0.08f, 0.1f };
    // Keep the ensemble effect available, but do not make it part of the
    // default timing cost.  Users who want a pronounced "separate singers"
    // effect can still raise these controls.
    const float defaultMicroDelayMs[kNumHarmonyVoices] = { 0.0f, 3.0f, 6.0f, 9.0f };

    auto intervalNames = getIntervalNames();

    for (int i = 0; i < kNumHarmonyVoices; ++i)
    {
        juce::String idx(i + 1);

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ "voiceEnable" + idx, 1 }, "Voice " + idx + " Enable", defaultEnabled[i]));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ "voiceSolo" + idx, 1 }, "Voice " + idx + " Solo", false));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ "voiceInterval" + idx, 1 }, "Voice " + idx + " Interval",
            intervalNames, defaultIntervalIdx[i]));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voiceLevel" + idx, 1 }, "Voice " + idx + " Level",
            Range(0.0f, 1.0f, 0.001f), defaultLevels[i]));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voicePan" + idx, 1 }, "Voice " + idx + " Pan",
            Range(-1.0f, 1.0f, 0.001f), defaultPans[i]));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voiceFormant" + idx, 1 }, "Voice " + idx + " Formant",
            Range(-1.0f, 1.0f, 0.001f), 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voiceFineTune" + idx, 1 }, "Voice " + idx + " Fine Tune",
            Range(-50.0f, 50.0f, 0.1f), 0.0f, "cents"));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voiceTone" + idx, 1 }, "Voice " + idx + " Tone",
            Range(0.0f, 1.0f, 0.001f), defaultTone[i]));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voiceSaturation" + idx, 1 }, "Voice " + idx + " Saturation",
            Range(0.0f, 1.0f, 0.001f), defaultSaturation[i]));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "voiceMicroDelay" + idx, 1 }, "Voice " + idx + " Micro Delay",
            Range(0.0f, 45.0f, 0.1f), defaultMicroDelayMs[i], "ms"));
    }

    // --- CHARACTER / HUMANIZE ---
    add01("humanize", "Humanize", 0.3f);
    add01("character", "Character", 0.0f);
    add01("spread", "Spread", 0.5f);

    // --- AMBIENCE ---
    add01("ambience", "Ambience", 0.2f);

    // --- MIX ---
    add01("harmony", "Harmony", 0.5f);

    return { params.begin(), params.end() };
}

void MirrorAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate;

    voiceBuffer.prepare(sampleRate, 1.0f);
    pitchDetector.prepare(sampleRate);
    pitchCorrector.prepare(sampleRate);

    dryVoice.prepare(sampleRate);
    dryFormantProcL = FormantTilt();
    dryFormantProcR = FormantTilt();

    for (int i = 0; i < kNumHarmonyVoices; ++i)
    {
        harmonyVoices[(size_t) i].prepare(sampleRate);
        harmonyFormant[(size_t) i] = FormantTilt();
        harmonyHumanize[(size_t) i].prepare(sampleRate, 1000 + i * 137);
        harmonyMicroDelay[(size_t) i].prepare(sampleRate);
        voiceRatioSmoothed[(size_t) i] = 1.0f;
        voiceLastMidi[(size_t) i] = 69.0f + (float) i * 3.0f;
        voiceToneState[(size_t) i] = 0.0f;
    }

    ambienceApL1.prepare((int) (sampleRate * 0.009), 0.55f);
    ambienceApL2.prepare((int) (sampleRate * 0.015), 0.45f);
    ambienceApR1.prepare((int) (sampleRate * 0.011), 0.55f);
    ambienceApR2.prepare((int) (sampleRate * 0.017), 0.45f);

    numHeldNotes = 0;
    harmonyVoicing = 0.0f;

    dryLevelSmoothed.reset(sampleRate, 0.03);
    harmonyLevelSmoothed.reset(sampleRate, 0.03);
    dryWidthSmoothed.reset(sampleRate, 0.05);
    for (auto& s : voiceLevelSmoothed) s.reset(sampleRate, 0.03);
    for (auto& s : voicePanSmoothed) s.reset(sampleRate, 0.05);

    dryLevelSmoothed.setCurrentAndTargetValue(*apvts.getRawParameterValue("dry"));
    harmonyLevelSmoothed.setCurrentAndTargetValue(*apvts.getRawParameterValue("harmony"));
    dryWidthSmoothed.setCurrentAndTargetValue(*apvts.getRawParameterValue("dryWidth"));
}

void MirrorAudioProcessor::releaseResources() {}

bool MirrorAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    return true;
}

void MirrorAudioProcessor::handleMidiMessage(const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        int note = m.getNoteNumber();
        bool alreadyHeld = false;
        for (int i = 0; i < numHeldNotes; ++i)
            if (heldNotes[(size_t) i] == note) { alreadyHeld = true; break; }

        if (!alreadyHeld && numHeldNotes < kMaxHeldNotes)
        {
            heldNotes[(size_t) numHeldNotes] = note;
            ++numHeldNotes;
            std::sort(heldNotes.begin(), heldNotes.begin() + numHeldNotes);
        }
    }
    else if (m.isNoteOff() || (m.isNoteOn() && m.getVelocity() == 0))
    {
        int note = m.getNoteNumber();
        for (int i = 0; i < numHeldNotes; ++i)
        {
            if (heldNotes[(size_t) i] == note)
            {
                for (int j = i; j < numHeldNotes - 1; ++j)
                    heldNotes[(size_t) j] = heldNotes[(size_t) (j + 1)];
                --numHeldNotes;
                break;
            }
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        numHeldNotes = 0;
    }
}

void MirrorAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    for (const auto metadata : midiMessages)
        handleMidiMessage(metadata.getMessage());

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;

    int rootNote = (int) *apvts.getRawParameterValue("rootNote");
    int scaleType = (int) *apvts.getRawParameterValue("scaleType");
    float tracking = *apvts.getRawParameterValue("tracking");
    float glide = *apvts.getRawParameterValue("glide");
    bool freeze = *apvts.getRawParameterValue("freeze") > 0.5f;
    int mode = (int) *apvts.getRawParameterValue("mode");

    float humanizeAmt = *apvts.getRawParameterValue("humanize");
    float character = *apvts.getRawParameterValue("character");
    float spread = *apvts.getRawParameterValue("spread") * 2.0f;
    float ambienceAmt = *apvts.getRawParameterValue("ambience");

    float dryPanP = *apvts.getRawParameterValue("dryPan");
    float dryFormantP = *apvts.getRawParameterValue("dryFormant");
    float dryPitchSemis = *apvts.getRawParameterValue("dryPitch");

    dryLevelSmoothed.setTargetValue(*apvts.getRawParameterValue("dry"));
    harmonyLevelSmoothed.setTargetValue(*apvts.getRawParameterValue("harmony"));
    dryWidthSmoothed.setTargetValue(*apvts.getRawParameterValue("dryWidth"));

    struct VoiceParams
    {
        bool enable, solo; int intervalIdx; float formant, fineTune, tone, saturation, microDelayMs;
    };
    std::array<VoiceParams, kNumHarmonyVoices> vp;
    bool anySolo = false;
    for (int i = 0; i < kNumHarmonyVoices; ++i)
    {
        juce::String idx(i + 1);
        vp[(size_t) i].enable = *apvts.getRawParameterValue("voiceEnable" + idx) > 0.5f;
        vp[(size_t) i].solo = *apvts.getRawParameterValue("voiceSolo" + idx) > 0.5f;
        vp[(size_t) i].intervalIdx = (int) *apvts.getRawParameterValue("voiceInterval" + idx);
        vp[(size_t) i].formant = *apvts.getRawParameterValue("voiceFormant" + idx)
                                  + character * 0.08f * ((i % 2 == 0) ? 1.0f : -1.0f);
        vp[(size_t) i].fineTune = *apvts.getRawParameterValue("voiceFineTune" + idx);
        vp[(size_t) i].tone = juce::jlimit(0.0f, 1.0f, *apvts.getRawParameterValue("voiceTone" + idx) + character * 0.1f);
        vp[(size_t) i].saturation = juce::jlimit(0.0f, 1.0f, *apvts.getRawParameterValue("voiceSaturation" + idx) + character * 0.12f);
        vp[(size_t) i].microDelayMs = *apvts.getRawParameterValue("voiceMicroDelay" + idx);

        voiceLevelSmoothed[(size_t) i].setTargetValue(*apvts.getRawParameterValue("voiceLevel" + idx));
        float panSpreadAmt = juce::jlimit(0.0f, 2.0f, spread + character * 0.1f);
        voicePanSmoothed[(size_t) i].setTargetValue(*apvts.getRawParameterValue("voicePan" + idx) * panSpreadAmt);
        if (vp[(size_t) i].solo) anySolo = true;
    }

    float glideCoeff = juce::jmap(juce::jlimit(0.0f, 1.0f, glide), 0.0f, 1.0f, 0.4f, 0.0015f);

    auto* channelL = buffer.getWritePointer(0);
    auto* channelR = buffer.getWritePointer(1);

    for (int n = 0; n < numSamples; ++n)
    {
        float dryL = channelL[n];
        float dryR = channelR[n];
        float monoIn = 0.5f * (dryL + dryR);

        voiceBuffer.write(monoIn);
        pitchDetector.pushSample(monoIn);

        float detectedFreq = pitchDetector.getFrequency();
        float confidence = pitchDetector.getConfidence();

        float leadRatio;
        if (freeze)
        {
            leadRatio = frozenLeadRatio;
        }
        else
        {
            leadRatio = pitchCorrector.process(detectedFreq, confidence, rootNote, scaleType, tracking);
            frozenLeadRatio = leadRatio;
        }

        float dryProcL, dryProcR;
        if (std::abs(dryPitchSemis) < 0.001f)
        {
            dryProcL = dryL;
            dryProcR = dryR;
        }
        else
        {
            float dryRatio = std::pow(2.0f, dryPitchSemis / 12.0f);
            float shifted = dryVoice.process(voiceBuffer, dryRatio, detectedFreq);
            dryProcL = shifted;
            dryProcR = shifted;
        }
        // A pitch shift moves formants with the source.  Counteracting part
        // of that movement makes upward voices less chipmunk-like and
        // downward voices less muffled; the user control remains additive.
        const float dryFormantAmount = juce::jlimit(-1.0f, 1.0f,
            dryFormantP - 0.45f * dryPitchSemis / 12.0f);
        if (std::abs(dryFormantAmount) > 0.001f)
        {
            dryProcL = dryFormantProcL.process(dryProcL, dryFormantAmount);
            dryProcR = dryFormantProcR.process(dryProcR, dryFormantAmount);
        }

        // YIN confidence is a useful voiced/unvoiced detector.  Fading the
        // harmony bus around weakly pitched material avoids the metallic,
        // bubbling quality granular shifters otherwise create on breaths,
        // sibilants and room noise.  The slower release preserves legato.
        const float voicingTarget = confidence > 0.40f ? 1.0f : 0.0f;
        const float voicingCoeff = voicingTarget > harmonyVoicing ? 0.008f : 0.001f;
        harmonyVoicing += (voicingTarget - harmonyVoicing) * voicingCoeff;

        float dryWidthNow = dryWidthSmoothed.getNextValue() * 2.0f;
        float mid = 0.5f * (dryProcL + dryProcR);
        float side = 0.5f * (dryProcL - dryProcR) * dryWidthNow;
        float widenedL = mid + side;
        float widenedR = mid - side;
        float dryPanPos = (juce::jlimit(-1.0f, 1.0f, dryPanP) * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;
        float dryOutL = widenedL * std::cos(dryPanPos) * 1.4142f;
        float dryOutR = widenedR * std::sin(dryPanPos) * 1.4142f;

        float harmonySumL = 0.0f, harmonySumR = 0.0f;

        int rawBaseMidi = (detectedFreq > 20.0f)
            ? PitchCorrector::nearestScaleMidi(detectedFreq, rootNote, scaleType)
            : lastStableBaseMidi;
        if (confidence > 0.45f)
            lastStableBaseMidi = rawBaseMidi;
        int baseMidi = lastStableBaseMidi;

        int localHeld = numHeldNotes;

        std::array<int, kNumHarmonyVoices> assignedMidiNote {};
        std::array<bool, kMaxHeldNotes> noteClaimed {};
        if (mode == 1 && localHeld > 0)
        {
            for (int v = 0; v < kNumHarmonyVoices; ++v)
            {
                int bestNoteIdx = -1;
                float bestDist = 1.0e9f;
                for (int nIdx = 0; nIdx < localHeld; ++nIdx)
                {
                    if (noteClaimed[(size_t) nIdx]) continue;
                    float dist = std::abs((float) heldNotes[(size_t) nIdx] - voiceLastMidi[(size_t) v]);
                    if (dist < bestDist) { bestDist = dist; bestNoteIdx = nIdx; }
                }
                if (bestNoteIdx == -1)
                {
                    for (int nIdx = 0; nIdx < localHeld; ++nIdx)
                    {
                        float dist = std::abs((float) heldNotes[(size_t) nIdx] - voiceLastMidi[(size_t) v]);
                        if (dist < bestDist) { bestDist = dist; bestNoteIdx = nIdx; }
                    }
                }
                else
                {
                    noteClaimed[(size_t) bestNoteIdx] = true;
                }
                assignedMidiNote[(size_t) v] = heldNotes[(size_t) bestNoteIdx];
            }
        }

        for (int i = 0; i < kNumHarmonyVoices; ++i)
        {
            bool active = vp[(size_t) i].enable && (!anySolo || vp[(size_t) i].solo);

            if (mode == 1 && localHeld == 0)
                active = false;

            if (!active)
            {
                voiceRatioSmoothed[(size_t) i] += (1.0f - voiceRatioSmoothed[(size_t) i]) * glideCoeff;
                continue;
            }

            const auto& interval = kMusicalIntervals[(size_t) vp[(size_t) i].intervalIdx];
            auto hz = harmonyHumanize[(size_t) i].tick(humanizeAmt);
            float fineTuneCents = vp[(size_t) i].fineTune;

            float targetRatio;

            if (mode == 0)
            {
                if (scaleType == PitchCorrector::Chromatic)
                {
                    float semis = (float) interval.semitones + hz.pitchCents / 100.0f + fineTuneCents / 100.0f;
                    targetRatio = leadRatio * std::pow(2.0f, semis / 12.0f);
                }
                else
                {
                    int targetMidi = PitchCorrector::shiftByScaleSteps(baseMidi, rootNote, scaleType, interval.scaleSteps);
                    float targetFreq = PitchCorrector::midiToFreq(targetMidi)
                                        * std::pow(2.0f, (hz.pitchCents + fineTuneCents) / 1200.0f);
                    targetRatio = (detectedFreq > 20.0f) ? (targetFreq / detectedFreq) : 1.0f;
                }
            }
            else
            {
                int midiNote = assignedMidiNote[(size_t) i];
                voiceLastMidi[(size_t) i] = (float) midiNote;
                float targetFreq = PitchCorrector::midiToFreq(midiNote)
                                    * std::pow(2.0f, (hz.pitchCents + fineTuneCents) / 1200.0f);
                targetRatio = (detectedFreq > 20.0f) ? (targetFreq / detectedFreq) : 1.0f;
            }

            voiceRatioSmoothed[(size_t) i] += (targetRatio - voiceRatioSmoothed[(size_t) i]) * glideCoeff;

            float raw = harmonyVoices[(size_t) i].process(voiceBuffer,
                voiceRatioSmoothed[(size_t) i], detectedFreq);
            const float shiftSemitones = 12.0f * std::log2(
                juce::jmax(0.01f, voiceRatioSmoothed[(size_t) i]));
            const float formantAmount = juce::jlimit(-1.0f, 1.0f,
                vp[(size_t) i].formant - 0.45f * shiftSemitones / 12.0f);
            raw = harmonyFormant[(size_t) i].process(raw, formantAmount);

            float toneCoeff = juce::jmap(vp[(size_t) i].tone, 0.0f, 1.0f, 0.98f, 0.55f);
            voiceToneState[(size_t) i] += toneCoeff * (raw - voiceToneState[(size_t) i]);
            raw = voiceToneState[(size_t) i];

            float satAmt = 1.0f + vp[(size_t) i].saturation * 0.8f;
            raw = std::tanh(raw * satAmt) / std::tanh(satAmt);

            raw *= (1.0f + hz.ampMod);

            // Humanize already produces a very slow timing drift.  Feeding it
            // to the fractional delay gives each voice gentle motion instead
            // of a static doubled copy.
            const float humanizedDelayMs = juce::jlimit(0.0f, 45.0f,
                vp[(size_t) i].microDelayMs + hz.timeMs);
            raw = harmonyMicroDelay[(size_t) i].process(raw, humanizedDelayMs);
            raw *= harmonyVoicing;

            float level = voiceLevelSmoothed[(size_t) i].getNextValue();
            float pan = voicePanSmoothed[(size_t) i].getNextValue();
            float panPos = (juce::jlimit(-1.0f, 1.0f, pan) * 0.5f + 0.5f) * juce::MathConstants<float>::halfPi;

            harmonySumL += raw * level * std::cos(panPos);
            harmonySumR += raw * level * std::sin(panPos);
        }

        if (ambienceAmt > 0.001f)
        {
            float diffL = ambienceApL2.process(ambienceApL1.process(harmonySumL));
            float diffR = ambienceApR2.process(ambienceApR1.process(harmonySumR));
            harmonySumL = harmonySumL * (1.0f - ambienceAmt * 0.5f) + diffL * ambienceAmt * 0.5f;
            harmonySumR = harmonySumR * (1.0f - ambienceAmt * 0.5f) + diffR * ambienceAmt * 0.5f;
        }

        float harmonyLevelNow = harmonyLevelSmoothed.getNextValue();
        float wetL = harmonySumL * harmonyLevelNow;
        float wetR = harmonySumR * harmonyLevelNow;

        float dryNow = dryLevelSmoothed.getNextValue();
        float outL = dryOutL * dryNow + wetL;
        float outR = dryOutR * dryNow + wetR;

        channelL[n] = std::tanh(outL);
        channelR[n] = std::tanh(outR);
    }

    currentDetectedFreq.store(pitchDetector.getFrequency());
    currentConfidence.store(pitchDetector.getConfidence());
    currentHeldNoteCount.store(numHeldNotes);
}

juce::AudioProcessorEditor* MirrorAudioProcessor::createEditor()
{
    return new MirrorAudioProcessorEditor(*this);
}

void MirrorAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MirrorAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MirrorAudioProcessor();
}
