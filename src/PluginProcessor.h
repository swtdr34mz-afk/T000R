/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* T000R! as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h), its
 * parameters for the host (automation, saved with the project), and - saved with the project too - the pattern (its
 * eight variations, the chain), the morph target. MIDI in: the General MIDI drum notes play the ten channels (36 BD,
 * 38 SD, 41 LT, 45 HT, 37 RS, 39 HC, 42 CH, 46 OH, 49 CC, 51 RC); CC 74 sweeps the analog filter around its knob.
 * The sequencer runs on the host's transport; with the host stopped (and in the standalone app) on its own clock,
 * started and stopped with KICK OFF / TIME OUT. Every channel can also have its own output (the extra outputs: on in
 * the host, the channel leaves the mix). */
#pragma once
#include "HostClock.h"
#include <memory>
#include <limits>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "SwtdRemote.h"
#include "SwtdLink.h"
#include "../common/SwtdUndo.h"
#include "../common/SwtdStems.h"

/* the clock the panel's lights and the scoreboard go by: the computer's, or (for the film tool, which draws slower
 * than real time) a clock of its own */
namespace toorclock
{
inline std::atomic<juce::int64> &fixed()
{
    static std::atomic<juce::int64> v{-1};
    return v;
}
inline juce::uint32 now()
{
    auto f = fixed().load();
    return f >= 0 ? (juce::uint32)f : juce::Time::getMillisecondCounter();
}
} // namespace toorclock

class ToorProcessor : public juce::AudioProcessor, public swtd::stems::Host
{
public:
    /* STEMS: every track as its own WAV, and the mix (common/SwtdStems.h) */
    swtd::stems::Job stemJob() override;
    void stemSetup(juce::AudioProcessor &copy, bool split) override;
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    std::atomic<bool> beat{false};             /* D4WN's BEAT leads: it says when, this machine adds the steps' details (SWTD Link) */
    /* UNDO | REDO: every change of the pattern or the preset (message thread) */
    swtd::History history;
    void beforePattern(const char *what);
    void beforePreset();
    void setInstRec(bool on);
    std::atomic<bool> dawMode{false};          /* DAWLESS (the sequencer plays) or DAW (it stays quiet: the DAW plays the notes) */
    ToorProcessor();
    ~ToorProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "T000R!"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    /* VST3: an endless tail, so hosts that put quiet tracks to sleep (Bitwig: a track that is not selected or armed and
       gets no MIDI) keep running the plugin, and the built-in sequencer keeps playing. Other formats: the real 4 s. */
    double getTailLengthSeconds() const override
    {
        return wrapperType == wrapperType_VST3 ? std::numeric_limits<double>::infinity() : 4.0;
    }

    /* the presets (the DAW's programs): the factory ones, then the user's own (Documents/T000R/Presets). A preset is
     * the kit and its pattern. */
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    static juce::File presetFolder();
    void loadUserPresets();
    int savePreset(const juce::String &name);
    bool presetEdited();
    int numFactory() const;
    juce::String userPresetName(int i) const { return i >= 0 && i < (int)userPresets.size() ? userPresets[(size_t)i].name : juce::String(); }
    int numUser() const { return (int)userPresets.size(); }

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *stepSwitch(int s) const { return stepParam[s]; }
    juce::RangedAudioParameter *separateOuts() const { return apvts.getParameter("sep_outs"); }
    juce::RangedAudioParameter *param(int p) const { return p >= 0 && p < (int)params.size() ? params[(size_t)p] : nullptr; }
    float value(int p) const { return param(p) != nullptr ? param(p)->getValue() : 0.0f; }
    void setValue(int p, float v);

    /* the pattern: the panel's copy; changes reach the engine at the next block */
    tr::Pattern pattern() const;
    void setPattern(const tr::Pattern &p);       /* (by hand: UNDO takes it back) */
    void putPattern(const tr::Pattern &p);
    std::atomic<int> curVar{0};
    void selectVariation(int v);
    void hit(int track, float vel);              /* a step key in INST PLAY */
    std::atomic<bool> instRec{false};            /* INST REC: hits while it plays go into the pattern */
    std::atomic<bool> fillOnce{false};           /* FILL IN */
    void storeMorph();                           /* MORPH EDIT: the knobs now, as the target */
    bool morphStored() const { return morphSet.load(); }
    void clearMorph();

    void setInternalPlay(bool on) { internalPlay.store(on); }
    uint32_t firedNum(int i) const { return engine->fired[i].load(); }   /* (the clock's test) */
    bool internalPlaying() const { return internalPlay.load(); }
    bool playing() const { return hostPlaying.load() || internalPlay.load(); }
    std::atomic<bool> hostPlaying{false};

    /* the panel's state (kept while it is closed) */
    std::atomic<float> uiScale{0.7f};
    std::atomic<bool> seqOpen{false};              /* the SEQ view open (kept with the song) */
    std::atomic<bool> uiScaleSet{false};
    std::atomic<int> selTrack{0};                /* the channel the step keys and C1..C6 work on */
    std::atomic<bool> studio{false};             /* the STUDIO view */
    /* what the panel shows */
    std::atomic<int> stepNow{-1}, varNow{0}, barNow{0}, score{0};
    std::atomic<juce::uint32> goalAt{0};
    std::atomic<bool> inFill{false};
    std::atomic<juce::uint32> flashUntil[tr::NTR];
    std::atomic<float> level[tr::NTR];
    std::atomic<float> masterLevel{0.0f};
    std::atomic<bool> ownTempo{false};   /* TAP or TEMPO was used: its own tempo while the DAW stands still */
    tr::Variation clip;                  /* COPY / PASTE, the same for the panel and SEQ (message thread) */
    bool clipFull = false;
    std::atomic<float> bpmNow{120.0f};

    /* the SAMPLE engine: each channel's sample (a WAV / AIFF / FLAC / MP3 / OGG of the user's; its path saved with the
     * project and in presets - a file that has gone missing leaves the channel quiet, the path kept) */
    bool loadSample(int track, const juce::File &f);   /* the message thread; false: not a sound file */
    void clearSample(int track);
    juce::String sampleName(int track) const;          /* "" none, else the file's name ("(missing) ..." when gone) */
    juce::String samplePath[tr::NTR];

    /* the phone remote (swtd-remote/): KICK OFF, the variations, FILL IN, swing, accent, tempo, MORPH, the mutes, the
     * ten faders, the master and the presets from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"T000R!", juce::Colour(0xff7ad83a), this};
    void setupRemote();

private:
    std::unique_ptr<tr::Engine> engine;
    /* (every sample ever loaded stays alive till the plugin goes: the audio thread may still be playing an old one) */
    std::vector<std::shared_ptr<tr::SampleData>> sampleStore;
    juce::String sampleMissing[tr::NTR];
    std::vector<juce::RangedAudioParameter *> params;
    /* the step keys as host switches (see createLayout) */
    struct StepSync : juce::Timer, juce::AudioProcessorParameter::Listener {
        explicit StepSync(ToorProcessor &p) : proc(p) {}
        ToorProcessor &proc;
        std::atomic<bool> quiet{false};
        int shownVar = -1, shownTrack = -1;   /* (what the step and variation switches show: the message thread) */
        void parameterValueChanged(int index, float v) override;
        void parameterGestureChanged(int, bool) override {}
        void timerCallback() override;
    };
    juce::RangedAudioParameter *stepParam[tr::NSTEP] = {};
    std::atomic<int> stepWant[tr::NSTEP];
    juce::RangedAudioParameter *varParam[tr::NVAR] = {};
    std::atomic<int> varWant{-1};
    std::atomic<float> *sepOuts = nullptr;
    StepSync stepSync{*this};
    std::atomic<int> currentPreset{0};
    std::vector<float> presetLoaded;
    tr::Pattern presetPattern;
    std::atomic<bool> internalPlay{false};
    double internalPpq = 0.0;
    HostClock clock;                             /* (the DAW's, without its rounding) */
    bool engineWasInternal = false;
    double ppqNow = 0.0;
    std::vector<float> outScratch;     /* (the channels' own outputs, before they go to the host) */

    struct UserPreset {
        juce::String name;
        std::vector<float> v;
        tr::Pattern pat;
        juce::String samples[tr::NTR];   /* (the SAMPLE engine's files: their paths) */
    };
    std::vector<UserPreset> userPresets;

    mutable juce::SpinLock lock;      /* the pattern, the morph target: the panel and the audio thread */
    tr::Pattern patUi;
    std::atomic<int> patVersion{1};
    int patVersionEngine = 0;
    std::vector<float> morphUi;
    std::atomic<bool> morphSet{false};
    std::atomic<int> morphVersion{1};
    int morphVersionEngine = 0;
    float ccFilter = 0.0f;

    struct PadHit {
        int track;
        float vel;
    };
    juce::AbstractFifo hitFifo{64};
    std::array<PadHit, 64> hits;

    void handleMidi(const juce::MidiMessage &m, bool isPlaying);
    bool hostMessage(const juce::MidiMessage &m);     /* false: the panel holds the pattern, later */
    void writeLink(juce::XmlElement &xml) const;
    juce::MidiBuffer lateRows;
    void recordHit(int track);
    void applyPreset(const std::vector<float> &v, const tr::Pattern &p);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties buses();
    std::vector<float> valuesOf(int index) const;
    tr::Pattern patternOf(int index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToorProcessor)
};
