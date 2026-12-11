#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

using APVTS = juce::AudioProcessorValueTreeState;
using Range = juce::NormalisableRange<float>;

namespace
{
    // A log-ish skewed range for frequencies / times so the knob feels even.
    Range logRange (float lo, float hi)
    {
        Range r (lo, hi);
        r.setSkewForCentre (std::sqrt (lo * hi));
        return r;
    }
}

APVTS::ParameterLayout chaos::params::createLayout()
{
    using P = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    auto waveChoices = juce::StringArray { "Sine", "Saw", "Square", "Triangle" };

    p.push_back (std::make_unique<C> (osc1Wave, "Osc1 Wave", waveChoices, 1));
    p.push_back (std::make_unique<P> (osc1Level, "Osc1 Level", Range (0.0f, 1.0f), 0.5f));
    p.push_back (std::make_unique<P> (osc1Semi, "Osc1 Semi", Range (-24.0f, 24.0f, 1.0f), 0.0f));

    p.push_back (std::make_unique<C> (osc2Wave, "Osc2 Wave", waveChoices, 1));
    p.push_back (std::make_unique<P> (osc2Level, "Osc2 Level", Range (0.0f, 1.0f), 0.3f));
    p.push_back (std::make_unique<P> (osc2Semi, "Osc2 Semi", Range (-24.0f, 24.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<P> (osc2Detune, "Osc2 Detune", Range (-50.0f, 50.0f), 0.0f));

    p.push_back (std::make_unique<C> (filterType, "Filter Type",
                                      juce::StringArray { "LP", "BP", "HP" }, 0));
    p.push_back (std::make_unique<P> (filterCutoff, "Cutoff", logRange (60.0f, 16000.0f), 1200.0f));
    p.push_back (std::make_unique<P> (filterRes, "Resonance", Range (0.0f, 1.0f), 0.3f));
    p.push_back (std::make_unique<P> (filterEnvAmt, "Filter Env", Range (-1.0f, 1.0f), 0.4f));

    p.push_back (std::make_unique<P> (ampAttack, "Amp Attack", logRange (0.001f, 3.0f), 0.01f));
    p.push_back (std::make_unique<P> (ampDecay, "Amp Decay", logRange (0.02f, 4.0f), 0.2f));
    p.push_back (std::make_unique<P> (ampSustain, "Amp Sustain", Range (0.0f, 1.0f), 0.7f));
    p.push_back (std::make_unique<P> (ampRelease, "Amp Release", logRange (0.01f, 4.0f), 0.3f));

    p.push_back (std::make_unique<P> (fenvAttack, "FEnv Attack", logRange (0.001f, 3.0f), 0.01f));
    p.push_back (std::make_unique<P> (fenvDecay, "FEnv Decay", logRange (0.02f, 4.0f), 0.3f));
    p.push_back (std::make_unique<P> (fenvSustain, "FEnv Sustain", Range (0.0f, 1.0f), 0.3f));
    p.push_back (std::make_unique<P> (fenvRelease, "FEnv Release", logRange (0.01f, 4.0f), 0.3f));

    p.push_back (std::make_unique<P> (lfoRate, "LFO Rate", logRange (0.05f, 30.0f), 2.0f));
    p.push_back (std::make_unique<P> (lfoToCutoff, "LFO->Cutoff", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<P> (lfoToPitch, "LFO->Pitch", Range (0.0f, 1.0f), 0.0f));

    juce::StringArray divisions { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8D" };
    p.push_back (std::make_unique<juce::AudioParameterBool> (lfoSync, "LFO Sync", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (lfoDivision, "LFO Div", divisions, 3));

    p.push_back (std::make_unique<P> (lfo2Rate, "LFO2 Rate", logRange (0.05f, 30.0f), 4.0f));
    p.push_back (std::make_unique<P> (lfo2ToCutoff, "LFO2->Cutoff", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<P> (lfo2ToPitch, "LFO2->Pitch", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (lfo2Sync, "LFO2 Sync", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (lfo2Division, "LFO2 Div", divisions, 2));

    // Modulation matrix slots.
    juce::StringArray modSources { "LFO1", "LFO2", "AmpEnv", "FiltEnv", "Velocity" };
    juce::StringArray modDests   { "Off", "Cutoff", "Pitch", "Osc2 Lvl", "FM", "Pan", "Volume" };
    for (int i = 1; i <= chaos::params::kNumModSlots; ++i)
    {
        p.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::String::formatted (chaos::params::modSrcFmt, i),
            juce::String::formatted ("Mod%d Src", i), modSources, 0));
        p.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::String::formatted (chaos::params::modDstFmt, i),
            juce::String::formatted ("Mod%d Dst", i), modDests, 0));
        p.push_back (std::make_unique<P> (
            juce::String::formatted (chaos::params::modDepthFmt, i),
            juce::String::formatted ("Mod%d Depth", i), Range (-1.0f, 1.0f), 0.0f));
    }

    p.push_back (std::make_unique<P> (unisonVoices, "Unison", Range (1.0f, 7.0f, 1.0f), 1.0f));
    p.push_back (std::make_unique<P> (unisonDetune, "Detune", Range (0.0f, 1.0f), 0.2f));
    p.push_back (std::make_unique<P> (unisonWidth, "Width", Range (0.0f, 1.0f), 0.5f));
    p.push_back (std::make_unique<P> (fmAmount, "FM", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (monoMode, "Mono", false));
    p.push_back (std::make_unique<P> (glideTime, "Glide", logRange (0.001f, 1.0f), 0.001f));

    p.push_back (std::make_unique<P> (noiseLevel, "Noise", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (noiseType, "Noise Type",
                     juce::StringArray { "White", "Pink", "Crackle" }, 0));
    p.push_back (std::make_unique<P> (pitchEnvAmt, "Pitch Env", Range (0.0f, 48.0f), 0.0f));
    p.push_back (std::make_unique<P> (pitchEnvDecay, "Pitch Drop", logRange (0.005f, 1.0f), 0.08f));

    p.push_back (std::make_unique<juce::AudioParameterBool> (driveOn, "Drive On", false));
    p.push_back (std::make_unique<P> (driveAmt, "Drive", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (chorusOn, "Chorus On", false));
    p.push_back (std::make_unique<P> (chorusMix, "Chorus", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (phaserOn, "Phaser On", false));
    p.push_back (std::make_unique<P> (phaserMix, "Phaser", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (delayOn, "Delay On", false));
    p.push_back (std::make_unique<P> (delayMix, "Delay", Range (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<P> (delayTime, "Delay Time", logRange (0.02f, 1.5f), 0.3f));
    p.push_back (std::make_unique<P> (delayFeedback, "Delay FB", Range (0.0f, 0.9f), 0.35f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (reverbOn, "Reverb On", false));
    p.push_back (std::make_unique<P> (reverbMix, "Reverb", Range (0.0f, 1.0f), 0.0f));

    p.push_back (std::make_unique<P> (masterGain, "Master", Range (0.0f, 1.0f), 0.8f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (normalize, "Normalize", true));
    p.push_back (std::make_unique<P> (chaos, "Chaos", Range (0.0f, 1.0f), 0.6f));

    return { p.begin(), p.end() };
}

ChaosSynthProcessor::ChaosSynthProcessor()
    : AudioProcessor (BusesProperties()
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", chaos::params::createLayout())
{
    synth.addSound (new ChaosSound());
    for (int i = 0; i < kNumVoices; ++i)
        synth.addVoice (new ChaosVoice());
}

void ChaosSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    synth.setCurrentPlaybackSampleRate (sampleRate);
    midiCollector.reset (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = 2;

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<ChaosVoice*> (synth.getVoice (i)))
            v->prepare (spec);

    chorus.prepare (spec);
    phaser.prepare (spec);
    delayLine.prepare (spec);
    delayLine.reset();
    delayFeedbackState[0] = delayFeedbackState[1] = 0.0f;
    reverb.prepare (spec);

    // Safety limiter: threshold just below 0 dBFS so only peaks that would
    // clip/blast get caught; fast release so it's transparent on normal audio.
    limiter.prepare (spec);
    limiter.setThreshold (-1.0f); // dB
    limiter.setRelease (50.0f);   // ms
}

bool ChaosSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        || out == juce::AudioChannelSet::mono();
}

ChaosVoice::Params ChaosSynthProcessor::gatherParams()
{
    using namespace chaos::params;
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    ChaosVoice::Params p;
    p.osc1Wave = (int) get (osc1Wave);
    p.osc1Level = get (osc1Level);
    p.osc1Semi = get (osc1Semi);
    p.osc2Wave = (int) get (osc2Wave);
    p.osc2Level = get (osc2Level);
    p.osc2Semi = get (osc2Semi);
    p.osc2Detune = get (osc2Detune);

    p.filterType = (int) get (filterType);
    p.cutoff = get (filterCutoff);
    p.res = get (filterRes);
    p.filterEnvAmt = get (filterEnvAmt);

    p.ampA = get (ampAttack); p.ampD = get (ampDecay);
    p.ampS = get (ampSustain); p.ampR = get (ampRelease);
    p.fA = get (fenvAttack); p.fD = get (fenvDecay);
    p.fS = get (fenvSustain); p.fR = get (fenvRelease);

    p.lfoRate = get (lfoRate);
    p.lfoToCutoff = get (lfoToCutoff);
    p.lfoToPitch = get (lfoToPitch);
    p.lfo2Rate = get (lfo2Rate);
    p.lfo2ToCutoff = get (lfo2ToCutoff);
    p.lfo2ToPitch = get (lfo2ToPitch);
    auto getId = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    for (int i = 0; i < chaos::params::kNumModSlots; ++i)
    {
        p.mods[i].src   = (int) getId (juce::String::formatted (chaos::params::modSrcFmt,   i + 1));
        p.mods[i].dst   = (int) getId (juce::String::formatted (chaos::params::modDstFmt,   i + 1));
        p.mods[i].depth =       getId (juce::String::formatted (chaos::params::modDepthFmt, i + 1));
    }
    p.noiseLevel = get (noiseLevel);
    p.noiseType = (int) get (noiseType);
    p.pitchEnvAmt = get (pitchEnvAmt);
    p.pitchEnvDecay = get (pitchEnvDecay);
    p.unisonVoices = (int) get (unisonVoices);
    p.unisonDetune = get (unisonDetune);
    p.unisonWidth = get (unisonWidth);
    p.fmAmount = get (fmAmount);
    p.glideTime = get (glideTime);
    // Drive toggle bypasses the stage without disturbing the rolled amount.
    p.drive = (get (driveOn) >= 0.5f) ? get (driveAmt) : 0.0f;
    return p;
}

void ChaosSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                        juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    // Hard-cut all voices if a randomize just requested it (no tail-off), so
    // the old patch stops instantly instead of ringing into the new one.
    if (panicRequested.exchange (false))
    {
        synth.allNotesOff (0, false);
        for (int i = 0; i < synth.getNumVoices(); ++i)
            if (auto* v = dynamic_cast<ChaosVoice*> (synth.getVoice (i)))
                v->hardReset();
        // Flush every effect tail too, or the old patch keeps ringing through
        // the delay/reverb/chorus/phaser after the voices are cut.
        reverb.reset();
        chorus.reset();
        phaser.reset();
        delayLine.reset();
        delayFeedbackState[0] = delayFeedbackState[1] = 0.0f;
        monoHeldNote = -1;
    }

    // Merge any GUI pad hits into the incoming MIDI.
    midiCollector.removeNextBlockOfMessages (midi, buffer.getNumSamples());

    // Mono mode (not in kit mode): collapse to a single sounding note by
    // injecting a note-off for the previously held note before each new
    // note-on, so only the latest note plays (and glides to it).
    if (! kitMode && apvts.getRawParameterValue (chaos::params::monoMode)->load() >= 0.5f)
    {
        juce::MidiBuffer mono;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            const int sample = meta.samplePosition;
            if (m.isNoteOn())
            {
                if (monoHeldNote >= 0 && monoHeldNote != m.getNoteNumber())
                    mono.addEvent (juce::MidiMessage::noteOff (m.getChannel(), monoHeldNote), sample);
                monoHeldNote = m.getNoteNumber();
                mono.addEvent (m, sample);
            }
            else if (m.isNoteOff())
            {
                if (m.getNoteNumber() == monoHeldNote)
                    monoHeldNote = -1;
                mono.addEvent (m, sample);
            }
            else
            {
                mono.addEvent (m, sample);
            }
        }
        midi.swapWith (mono);
    }

    auto params = gatherParams();

    // Tempo sync: if an LFO's Sync is on, override its rate (Hz) from the host
    // BPM and the chosen musical division. One full LFO cycle == division's
    // length in beats. Falls back to 120 BPM if the host reports none.
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto hostBpm = pos->getBpm())
                bpm = *hostBpm;
    const float beatsPerSec = (float) (bpm / 60.0);

    auto isOn = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() >= 0.5f; };
    if (isOn (chaos::params::lfoSync))
    {
        const int div = (int) apvts.getRawParameterValue (chaos::params::lfoDivision)->load();
        const float beats = chaos::params::divisionBeats (div);
        params.lfoRate = beatsPerSec / beats;   // cycles per second
    }
    if (isOn (chaos::params::lfo2Sync))
    {
        const int div = (int) apvts.getRawParameterValue (chaos::params::lfo2Division)->load();
        const float beats = chaos::params::divisionBeats (div);
        params.lfo2Rate = beatsPerSec / beats;
    }

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<ChaosVoice*> (synth.getVoice (i)))
        {
            v->setParams (params);
            v->setKit (kitMode, kitMode ? kitPieces : nullptr);
        }

    // Hi-hat choke: a closed-hat hit cuts any ringing open-hat voice, like a
    // real hi-hat pedal. If this block contains a closed-hat note-on, stop
    // voices currently playing the open-hat note.
    if (kitMode)
    {
        bool closedHatHit = false;
        for (const auto meta : midi)
            if (meta.getMessage().isNoteOn()
                && meta.getMessage().getNoteNumber() == chaos::kit::pieceNote (chaos::kit::ClosedHat))
                closedHatHit = true;

        if (closedHatHit)
        {
            const int openNote = chaos::kit::pieceNote (chaos::kit::OpenHat);
            for (int i = 0; i < synth.getNumVoices(); ++i)
            {
                auto* v = synth.getVoice (i);
                if (v->getCurrentlyPlayingNote() == openNote)
                    if (auto* cv = dynamic_cast<ChaosVoice*> (v))
                        cv->hardReset();
            }
        }
    }

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    auto p01 = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto on  = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() >= 0.5f; };

    // --- Chorus ---
    if (on (chaos::params::chorusOn))
    {
        const float mix = p01 (chaos::params::chorusMix);
        chorus.setMix (mix);
        chorus.setRate (0.8f);
        chorus.setDepth (0.4f);
        chorus.setCentreDelay (12.0f);
        chorus.setFeedback (0.2f);
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        chorus.process (ctx);
    }

    // --- Phaser ---
    if (on (chaos::params::phaserOn))
    {
        const float mix = p01 (chaos::params::phaserMix);
        phaser.setMix (mix);
        phaser.setRate (0.5f);
        phaser.setDepth (0.6f);
        phaser.setFeedback (0.4f);
        phaser.setCentreFrequency (600.0f);
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        phaser.process (ctx);
    }

    // --- Delay (simple stereo feedback delay, hand-rolled for dry/wet mix) ---
    if (on (chaos::params::delayOn))
    {
        const float mix = p01 (chaos::params::delayMix);
        const float fb  = p01 (chaos::params::delayFeedback);
        const float delaySamples = juce::jlimit (1.0f,
            (float) delayLine.getMaximumDelayInSamples(),
            p01 (chaos::params::delayTime) * (float) currentSampleRate);
        delayLine.setDelay (delaySamples);

        const int numCh = juce::jmin (2, buffer.getNumChannels());
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const float in = data[i];
                const float delayed = delayLine.popSample (ch);
                delayLine.pushSample (ch, in + delayed * fb);
                data[i] = in * (1.0f - mix) + delayed * mix;
            }
        }
    }

    // Reverb (skipped entirely when its toggle is off).
    const bool  revOn  = apvts.getRawParameterValue (chaos::params::reverbOn)->load() >= 0.5f;
    const float revMix = apvts.getRawParameterValue (chaos::params::reverbMix)->load();
    if (revOn && revMix > 0.001f)
    {
        reverbParams.wetLevel = revMix;
        reverbParams.dryLevel = 1.0f - revMix * 0.5f;
        reverbParams.roomSize = 0.6f;
        reverbParams.width = 1.0f;
        reverb.setParameters (reverbParams);

        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        reverb.process (ctx);
    }

    // Master gain.
    const float gain = apvts.getRawParameterValue (chaos::params::masterGain)->load();
    buffer.applyGain (gain);

    // Safety brickwall limiter (always on). Transparent on normal levels; only
    // tames the occasional patch that would clip or blast the ears.
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        limiter.process (ctx);
    }
}

void ChaosSynthProcessor::randomizeNow()
{
    const float c = apvts.getRawParameterValue (chaos::params::chaos)->load();
    if (kitMode)
        randomizer.randomizeKit (apvts, kitPieces, lockedPieces, c);
    else
        randomizer.randomize (apvts, currentCategory, c);
    // Hard-cut any sounding voices so the previous patch's tail does not ring
    // over the new sound. The actual kill happens at the top of the next
    // processBlock (audio thread) to stay thread-safe.
    panicRequested.store (true);
}

void ChaosSynthProcessor::randomizeAs (Randomizer::Category category)
{
    currentCategory = category;
    randomizeNow();
}

void ChaosSynthProcessor::setGenre (int g)
{
    randomizer.setGenre (g);
}

int ChaosSynthProcessor::getGenre() const
{
    return randomizer.getGenre();
}

void ChaosSynthProcessor::setKitMode (bool on)
{
    kitMode = on;
    if (on)
        randomizer.randomizeKit (apvts, kitPieces, lockedPieces, // roll a kit now
            apvts.getRawParameterValue (chaos::params::chaos)->load());
    panicRequested.store (true);
}

void ChaosSynthProcessor::setPieceLocked (int piece, bool locked)
{
    if (piece >= 0 && piece < chaos::kit::NumPieces)
        lockedPieces[piece] = locked;
}

bool ChaosSynthProcessor::isPieceLocked (int piece) const
{
    return piece >= 0 && piece < chaos::kit::NumPieces && lockedPieces[piece];
}

void ChaosSynthProcessor::triggerPiece (int piece)
{
    // Send the note-on now. The note-off is scheduled on the message thread via
    // a one-shot timer (below) rather than a future MIDI timestamp: a future
    // timestamp risks the collector placing the note-off only a few samples
    // after the note-on in the same block, gating the envelope open for an
    // instant -- which produced a thin, clicky hit.
    const int note = chaos::kit::pieceNote (piece);
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    auto on = juce::MidiMessage::noteOn (1, note, (juce::uint8) 110);
    on.setTimeStamp (now);
    midiCollector.addMessageToQueue (on);

    // Schedule the matching note-off ~250 ms later on the message thread.
    struct NoteOff : public juce::Timer
    {
        NoteOff (juce::MidiMessageCollector& c, int n) : collector (c), noteNum (n)
        { startTimer (250); }
        void timerCallback() override
        {
            auto off = juce::MidiMessage::noteOff (1, noteNum);
            off.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
            collector.addMessageToQueue (off);
            delete this; // one-shot
        }
        juce::MidiMessageCollector& collector;
        int noteNum;
    };
    new NoteOff (midiCollector, note);
}

juce::AudioProcessorEditor* ChaosSynthProcessor::createEditor()
{
    return new ChaosSynthEditor (*this);
}

void ChaosSynthProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
    {
        // Genre and kit mode aren't APVTS params; persist them alongside.
        xml->setAttribute ("chaosGenre", getGenre());
        xml->setAttribute ("chaosKitMode", kitMode ? 1 : 0);
        copyXmlToBinary (*xml, dest);
    }
}

void ChaosSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            setGenre (xml->getIntAttribute ("chaosGenre", chaos::genre::None));
            // Restore kit mode WITHOUT rolling a new kit (that would overwrite
            // the state we're loading). Just set the flag.
            kitMode = xml->getIntAttribute ("chaosKitMode", 0) != 0;
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
}

// JUCE entry point.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChaosSynthProcessor();
}
