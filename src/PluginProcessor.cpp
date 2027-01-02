/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdLink.h"
#include <cstring>
#include "PluginEditor.h"
#include "SwtdFolder.h"

using namespace tr;

namespace
{
juce::String textOf(int p, float v)
{
    char b[48];
    paramText(p, v, b, (int)sizeof b);
    return b;
}
} // namespace

/* ----------------------------------------------------------------------------- the parameters, the outputs */
juce::AudioProcessorValueTreeState::ParameterLayout ToorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < numParams(); ++p) {
        const ParamDef &d = tr::params()[(size_t)p];
        juce::ParameterID id{d.id, 1};
        switch (d.kind) {
        case K_ONOFF:
            layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, d.def >= 0.5f));
            break;
        case K_CHOICE: {
            juce::StringArray c;
            for (int i = 0; i < d.steps; ++i)
                c.add(d.choices[i]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, c, stepOf(p, d.def)));
            break;
        }
        default:
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, d.name, juce::NormalisableRange<float>(0.0f, 1.0f), d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([p](float v, int) { return textOf(p, v); })));
            break;
        }
    }
    /* the 16 step keys as switches for the host (MIDI mapping, Ableton's Configure): the selected channel's steps in
     * the selected variation. They follow the panel; they aren't sound settings */
    for (int s = 0; s < NSTEP; ++s)
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{juce::String::formatted("step_%02d", s + 1), 1},
                                                              "Step " + juce::String(s + 1), false));
    /* SEPARATE OUTS: a channel with its own output leaves the stereo mix (off: it stays in the mix too, as before) */
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"sep_outs", 1}, "Separate Outs", false));
    /* the variation keys A-H for the host (MIDI mapping, Ableton's Configure): any change on one chooses that variation
     * (a pad's press or its toggle back), the panel's choice is shown back on them */
    for (int v = 0; v < NVAR; ++v)
        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{juce::String("var_") + (char)('a' + v), 1}, juce::String("Variation ") + (char)('A' + v), v == 0));
    return layout;
}

juce::AudioProcessor::BusesProperties ToorProcessor::buses()
{
    BusesProperties b;
    b = b.withOutput("Mix", juce::AudioChannelSet::stereo(), true);
    for (int t = 0; t < NTR; ++t)
        b = b.withOutput(juce::String(TR_SHORT[t]) + " Out", juce::AudioChannelSet::stereo(), false);
    return b;
}

ToorProcessor::ToorProcessor()
    : AudioProcessor(buses()), apvts(*this, nullptr, "T000R", createLayout()), engine(std::make_unique<Engine>())
{
    params.resize((size_t)numParams());
    for (int p = 0; p < numParams(); ++p)
        params[(size_t)p] = apvts.getParameter(tr::params()[(size_t)p].id);
    for (int t = 0; t < NTR; ++t) {
        flashUntil[t].store(0);
        level[t].store(0.0f);
    }
    engine->prepare(48000.0f);
    morphUi.assign((size_t)numParams(), 0.0f);
    loadUserPresets();
    /* the first preset: its pattern (its knobs: the parameters' starting point) */
    auto v = valuesOf(0);
    applyPreset(v, patternOf(0));
    presetLoaded = v;
    presetPattern = patternOf(0);
    setupRemote();
    sepOuts = apvts.getRawParameterValue("sep_outs");
    for (int s = 0; s < NSTEP; ++s) {
        stepParam[s] = apvts.getParameter(juce::String::formatted("step_%02d", s + 1));
        stepParam[s]->addListener(&stepSync);
        stepWant[s].store(-1);
    }
    for (int v = 0; v < NVAR; ++v) {
        varParam[v] = apvts.getParameter(juce::String("var_") + (char)('a' + v));
        varParam[v]->addListener(&stepSync);
    }
    stepSync.startTimerHz(30);
}

ToorProcessor::~ToorProcessor()
{
    stepSync.stopTimer();
    for (auto *p : stepParam)
        if (p != nullptr)
            p->removeListener(&stepSync);
    for (auto *p : varParam)
        if (p != nullptr)
            p->removeListener(&stepSync);
}

/* the step switches: a host's (or a controller's) change sets the step; the panel's steps are shown back on them */
void ToorProcessor::StepSync::parameterValueChanged(int index, float v)
{
    if (quiet.load())
        return;
    for (int s = 0; s < NSTEP; ++s)
        if (proc.stepParam[s] != nullptr && proc.stepParam[s]->getParameterIndex() == index)
            proc.stepWant[s].store(v >= 0.5f ? 1 : 0);
    for (int k = 0; k < NVAR; ++k)
        if (proc.varParam[k] != nullptr && proc.varParam[k]->getParameterIndex() == index && v >= 0.5f)
            proc.varWant.store(k);   /* (a key going off chooses nothing) */
}

void ToorProcessor::StepSync::timerCallback()
{
    const int w = proc.varWant.exchange(-1);
    if (w >= 0)
        proc.selectVariation(w);
    const int t = proc.selTrack.load(), var = proc.curVar.load();
    /* a new variation or channel: the step switches follow without telling the host it was an edit (else Ableton's
     * Configure picks up the steps instead of the variation key); the host reads the values afresh */
    const bool moved = (var != shownVar || t != shownTrack), first = shownVar < 0;
    bool refresh = false;
    bool changed = false;
    auto p = proc.pattern();
    for (int s = 0; s < NSTEP; ++s) {
        int w = proc.stepWant[s].exchange(-1);
        if (w >= 0 && (p.v[var].s[t][s].on != 0) != (w == 1)) {
            p.v[var].s[t][s].on = (uint8_t)(w == 1 ? 1 : 0);   /* (its chance, hits and timing stay) */
            changed = true;
        }
    }
    if (changed)
        proc.putPattern(p);
    quiet = true;
    for (int s = 0; s < NSTEP; ++s) {
        float on = p.v[var].s[t][s].on ? 1.0f : 0.0f;
        if (proc.stepParam[s] != nullptr && std::fabs(proc.stepParam[s]->getValue() - on) > 0.5f) {
            if (moved) {
                proc.stepParam[s]->setValue(on);
                refresh = true;
            } else
                proc.stepParam[s]->setValueNotifyingHost(on);
        }
    }
    /* the variation keys: the chosen one is the edit the host sees (and maps), the others go off quietly */
    for (int k = 0; k < NVAR; ++k) {
        auto *vp = proc.varParam[k];
        const float on = k == var ? 1.0f : 0.0f;
        if (vp == nullptr)
            continue;
        if (k == var && !first && (moved || w == k)) {
            swtd::gestureBegin(vp);
            vp->setValueNotifyingHost(on);
            swtd::gestureEnd(vp);
        } else if (std::fabs(vp->getValue() - on) > 0.5f) {
            vp->setValue(on);
            refresh = true;
        }
    }
    shownVar = var;
    shownTrack = t;
    quiet = false;
    if (refresh)
        proc.updateHostDisplay(ChangeDetails().withParameterInfoChanged(true));
}

/* one variation chosen (panel, phone, host): it plays alone, as on the panel (CHAIN builds a row of them) */
void ToorProcessor::selectVariation(int v)
{
    v = juce::jlimit(0, NVAR - 1, v);
    curVar = v;
    auto p = pattern();
    if (p.chain != (uint8_t)(1u << v)) {
        p.chain = (uint8_t)(1u << v);
        putPattern(p);
    }
}

/* the phone remote: what a phone on the Wi-Fi gets (the presets are the host's programs: the phone's < >) */
void ToorProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    auto id = [](int p) { return juce::String(tr::params()[(size_t)p].id); };
    remote.addValue("play", "Kick Off", "PERFORM", K::toggle, [this] { return playing() ? 1.0f : 0.0f; },
                    [this](float v) { setInternalPlay(v >= 0.5f); }, [this] { return juce::String(playing() ? "TIME OUT" : "KICK OFF"); });
    juce::StringArray vars;
    for (int i = 0; i < NVAR; ++i)
        vars.add(juce::String::charToString((juce::juce_wchar)('A' + i)));
    remote.addValue("variation", "Variation", "PERFORM", K::choice, [this] { return (float)curVar.load() / (float)(NVAR - 1); },
                    [this](float v) { selectVariation((int)std::lround(v * (float)(NVAR - 1))); },
                    [this] { return juce::String::charToString((juce::juce_wchar)('A' + curVar.load())); }, vars);
    remote.addAction("fill", "Fill In", "PERFORM", [this] { fillOnce = true; }, K::pad);
    remote.setLitGetter("fill", [this] { return fillOnce.load() || inFill.load(); });
    remote.addParam(id(gidx(G_SWING)), "Swing", "PERFORM");
    remote.addParam(id(gidx(G_ACCENT)), "Accent", "PERFORM");
    remote.addParam(id(gidx(G_TEMPO)), "Tempo", "PERFORM");
    remote.addParam(id(gidx(G_MORPH)), "Morph", "PERFORM", K::hfader);
    for (int t = 0; t < NTR; ++t)
        remote.addParam(id(pidx(t, TP_MUTE)), TR_SHORT[t], "MUTES", K::toggle);
    for (int t = 0; t < NTR; ++t)
        remote.addParam(id(pidx(t, TP_LEVEL)), TR_SHORT[t], "LEVELS", K::fader);
    remote.addParam(id(gidx(G_AFX_ON)), "Analog FX", "MASTER", K::toggle);
    remote.addParam(id(gidx(G_AFX_FILTER)), "Filter", "MASTER");
    remote.addParam(id(gidx(G_AFX_DRIVE)), "Drive", "MASTER");
    remote.addParam(id(gidx(G_MFX_ON)), "Master FX", "MASTER", K::toggle);
    remote.addParam(id(gidx(G_MFX_TYPE)), "FX Type", "MASTER", K::choice);
    remote.addParam(id(gidx(G_REV_LEVEL)), "Reverb", "MASTER");
    remote.addParam(id(gidx(G_DLY_LEVEL)), "Delay", "MASTER");
    remote.addParam(id(gidx(G_VOLUME)), "Volume", "MASTER");
    remote.setStatusGetter([this] {
        return getProgramName(getCurrentProgram()) + " - " + juce::String(bpmNow.load(), 1) + " BPM - VAR " +
               juce::String::charToString((juce::juce_wchar)('A' + curVar.load())) + (playing() ? " - PLAYING" : "") +
               (score.load() > 0 ? " - GOALS " + juce::String(score.load()) : "");
    });
    remote.start();
}

void ToorProcessor::setValue(int p, float v)
{
    if (auto *q = param(p)) {
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v));
        swtd::gestureEnd(q);
    }
}

/* ----------------------------------------------------------------------------- the presets */
int ToorProcessor::numFactory() const { return (int)factoryPresets().size(); }
int ToorProcessor::getNumPrograms() { return numFactory() + (int)userPresets.size(); }

std::vector<float> ToorProcessor::valuesOf(int index) const
{
    std::vector<float> v((size_t)numParams());
    if (index < numFactory())
        presetValues(factoryPresets()[(size_t)juce::jmax(0, index)], v.data());
    else
        v = userPresets[(size_t)(index - numFactory())].v;
    v.resize((size_t)numParams(), 0.0f);
    return v;
}

Pattern ToorProcessor::patternOf(int index) const
{
    if (index < numFactory())
        return factoryPresets()[(size_t)juce::jmax(0, index)].pat;
    return userPresets[(size_t)(index - numFactory())].pat;
}

void ToorProcessor::applyPreset(const std::vector<float> &v, const Pattern &p)
{
    for (int i = 0; i < numParams(); ++i)
        if (params[(size_t)i] != nullptr && std::fabs(params[(size_t)i]->getValue() - v[(size_t)i]) > 1e-6f)
            params[(size_t)i]->setValueNotifyingHost(v[(size_t)i]);
    int first = 0;
    for (int k = 0; k < NVAR; ++k)
        if (p.chain & (1u << k)) {
            first = k;
            break;
        }
    curVar = first;
    putPattern(p);
}

void ToorProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= getNumPrograms())
        return;
    if (juce::MessageManager::existsAndIsCurrentThread())
        beforePreset();
    currentPreset = index;
    auto v = valuesOf(index);
    /* (the tempo stays as it is while the host or the clock runs: a preset is a kit, the song's tempo is the song's) */
    if (playing())
        v[(size_t)gidx(G_TEMPO)] = value(gidx(G_TEMPO));
    /* (the mutes, the volume and the morph stay too: they belong to the performance) */
    for (int t = 0; t < NTR; ++t)
        v[(size_t)pidx(t, TP_MUTE)] = value(pidx(t, TP_MUTE));
    v[(size_t)gidx(G_VOLUME)] = value(gidx(G_VOLUME));
    v[(size_t)gidx(G_MORPH)] = value(gidx(G_MORPH));
    /* (a kit of the user's brings its samples along; the factory kits leave them where they are) */
    if (index >= numFactory())
        for (int t = 0; t < NTR; ++t) {
            const auto &path = userPresets[(size_t)(index - numFactory())].samples[t];
            if (path.isNotEmpty() && path != samplePath[t])
                loadSample(t, juce::File(path));
        }
    auto p = patternOf(index);
    applyPreset(v, p);
    presetLoaded = v;
    presetPattern = p;
}

const juce::String ToorProcessor::getProgramName(int index)
{
    if (index >= 0 && index < numFactory())
        return factoryPresets()[(size_t)index].name;
    if (index >= numFactory() && index - numFactory() < (int)userPresets.size())
        return userPresets[(size_t)(index - numFactory())].name;
    return {};
}

bool ToorProcessor::presetEdited()
{
    if ((int)presetLoaded.size() != numParams())
        return false;
    for (int p = 0; p < numParams(); ++p)
        if (isSound(p) && std::fabs(params[(size_t)p]->getValue() - presetLoaded[(size_t)p]) > 0.002f)
            return true;
    return patternToString(pattern()) != patternToString(presetPattern);
}

juce::File ToorProcessor::presetFolder()
{
    return swtd::folder::of("T000R").getChildFile("Presets");
}

void ToorProcessor::loadUserPresets()
{
    userPresets.clear();
    auto files = presetFolder().findChildFiles(juce::File::findFiles, false, "*.toor");
    files.sort();
    for (auto &f : files) {
        std::unique_ptr<juce::XmlElement> x(juce::XmlDocument::parse(f));
        if (!x || !x->hasTagName("T000R_PRESET"))
            continue;
        UserPreset u;
        u.name = x->getStringAttribute("name", f.getFileNameWithoutExtension());
        u.v.resize((size_t)numParams());
        for (int p = 0; p < numParams(); ++p)
            u.v[(size_t)p] = (float)juce::jlimit(0.0, 1.0, x->getDoubleAttribute(tr::params()[(size_t)p].id, tr::params()[(size_t)p].def));
        u.pat = patternFromString(x->getStringAttribute("pattern").toStdString());
        for (int t = 0; t < NTR; ++t)
            u.samples[t] = x->getStringAttribute(juce::String("sample_") + TR_ID[t]);
        userPresets.push_back(std::move(u));
    }
}

int ToorProcessor::savePreset(const juce::String &name)
{
    auto n = name.trim().isEmpty() ? juce::String("MY KIT") : name.trim().substring(0, 24);
    juce::XmlElement x("T000R_PRESET");
    x.setAttribute("name", n);
    for (int p = 0; p < numParams(); ++p)
        x.setAttribute(tr::params()[(size_t)p].id, (double)params[(size_t)p]->getValue());
    x.setAttribute("pattern", juce::String(patternToString(pattern())));
    for (int t = 0; t < NTR; ++t)
        if (samplePath[t].isNotEmpty())
            x.setAttribute(juce::String("sample_") + TR_ID[t], samplePath[t]);
    auto dir = presetFolder();
    if (!dir.createDirectory())
        return -1;
    auto f = dir.getChildFile(juce::File::createLegalFileName(n) + ".toor");
    if (!x.writeTo(f))
        return -1;
    loadUserPresets();
    for (int i = 0; i < (int)userPresets.size(); ++i)
        if (userPresets[(size_t)i].name == n) {
            currentPreset = numFactory() + i;
            presetLoaded = userPresets[(size_t)i].v;
            presetPattern = userPresets[(size_t)i].pat;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return numFactory() + i;
        }
    return -1;
}

/* ----------------------------------------------------------------------------- the pattern, the morph */
Pattern ToorProcessor::pattern() const
{
    const juce::SpinLock::ScopedLockType l(lock);
    return patUi;
}

void ToorProcessor::beforePattern(const char *what)
{
    history.before(what, what, [this]() -> swtd::History::Restore {
        return [this, p = std::make_shared<Pattern>(pattern())] { putPattern(*p); };
    });
}

void ToorProcessor::beforePreset()
{
    history.before("preset", "PRESET", [this]() -> swtd::History::Restore {
        std::vector<float> v;
        for (auto *p : params)
            v.push_back(p != nullptr ? p->getValue() : 0.0f);
        juce::StringArray smp;
        for (auto &s : samplePath)
            smp.add(s);
        return [this, v, smp, p = std::make_shared<Pattern>(pattern()), was = std::make_shared<Pattern>(presetPattern), base = presetLoaded,
                k = currentPreset.load(), var = curVar.load()] {
            currentPreset = k;
            presetLoaded = base;
            presetPattern = *was;
            for (size_t i = 0; i < params.size(); ++i)
                if (params[i] != nullptr && ((int)i != gidx(G_TEMPO) || !playing()) && params[i]->getValue() != v[i]) {
                    swtd::gestureBegin(params[i]);
                    params[i]->setValueNotifyingHost(v[i]);
                    swtd::gestureEnd(params[i]);
                }
            for (int t = 0; t < NTR; ++t)
                if (samplePath[t] != smp[t]) { if (smp[t].isEmpty()) clearSample(t); else loadSample(t, juce::File(smp[t])); }
            curVar = var;
            putPattern(*p);
        };
    });
}

void ToorProcessor::setInstRec(bool on)
{
    if (on && !instRec.load()) {
        history.close();
        beforePattern("RECORDING");
        history.close();
    }
    instRec = on;
}

void ToorProcessor::setPattern(const Pattern &p)
{
    { const Pattern now = pattern(); if (std::memcmp(&now, &p, sizeof(Pattern)) == 0) return; }
    beforePattern("STEPS");
    putPattern(p);
}

void ToorProcessor::putPattern(const Pattern &p)
{
    const juce::SpinLock::ScopedLockType l(lock);
    patUi = p;
    patVersion.fetch_add(1);
}

void ToorProcessor::storeMorph()
{
    const juce::SpinLock::ScopedLockType l(lock);
    for (int p = 0; p < numParams(); ++p)
        morphUi[(size_t)p] = params[(size_t)p]->getValue();
    morphSet = true;
    morphVersion.fetch_add(1);
}

void ToorProcessor::clearMorph()
{
    const juce::SpinLock::ScopedLockType l(lock);
    morphSet = false;
    morphVersion.fetch_add(1);
}

void ToorProcessor::hit(int track, float vel)
{
    int a, n, b, m;
    hitFifo.prepareToWrite(1, a, n, b, m);
    if (n > 0) {
        hits[(size_t)a] = {track, vel};
        hitFifo.finishedWrite(1);
    }
}

/* INST REC: a hit while the pattern plays lands on the nearest step of the variation playing */
void ToorProcessor::recordHit(int track)
{
    const juce::SpinLock::ScopedTryLockType l(lock);
    if (!l.isLocked())
        return;
    long k = (long)std::floor(ppqNow * 4.0 + 0.5);
    if (k < 0)
        return;
    int var = varNow.load();
    Variation &v = patUi.v[juce::jlimit(0, NVAR - 1, var)];
    int s = (int)(k % v.last[track]);
    v.s[track][s].on = 1;
    patVersion.fetch_add(1);
    patVersionEngine = -1;     /* (the engine takes it at once, below) */
}

/* ----------------------------------------------------------------------------- the audio */
bool ToorProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto o = layouts.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono())
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); ++b) {
        auto s = layouts.outputBuses[b];
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo())
            return false;
    }
    return layouts.inputBuses.isEmpty();
}

void ToorProcessor::prepareToPlay(double sampleRate, int maxBlock)
{
    const juce::SpinLock::ScopedLockType l(lock);
    Pattern keep = engine->pat;
    engine->prepare((float)sampleRate);
    outScratch.assign((size_t)(2 * NTR * juce::jmax(64, maxBlock)), 0.0f);   /* (never asked for on the audio thread) */
    engine->pat = keep;
    patVersionEngine = 0;
    morphVersionEngine = 0;
    internalPpq = 0.0;
}

/* SWTD Link, for a host that leads: the variations A..H, and the chain as the song */
void ToorProcessor::writeLink(juce::XmlElement &xml) const
{
    const Pattern p = pattern();
    std::vector<int> chain;
    for (int v = 0; v < NVAR; ++v)
        if (p.chain & (1u << v))
            chain.push_back(v);
    const int cur = chain.empty() ? curVar.load() : chain[0];
    bool fits = leadLength(p.v[cur]) > 0;
    std::vector<swtd::link::Part> parts;
    if (chain.size() > 1)
        for (int v : chain) {
            fits = fits && leadLength(p.v[v]) > 0;
            swtd::link::Part q;
            q.name = juce::String::charToString((juce::juce_wchar)('A' + v)); q.pattern = v; q.bars = 1;
            parts.push_back(q);
        }
    if (!fits) { swtd::link::whole(xml, false); return; }          /* (tracks of 13 and 15 steps: not round in four bars, it plays itself) */
    std::vector<swtd::link::Pattern> ps;
    auto add = [&](int v) {
        const Variation &a = p.v[v];
        swtd::link::Pattern q;
        q.n = v; q.length = leadLength(a);
        q.name = juce::String::charToString((juce::juce_wchar)('A' + v));
        for (int t = 0; t < NTR; ++t) {
            swtd::link::Row w;
            w.note = TR_NOTE[t];
            for (int s = 0; s < q.length; ++s) {
                w.steps.push_back(a.s[t][s % juce::jmax(1, (int)a.last[t])].on == 0 ? 0 : a.accent[s % NSTEP] ? 127 : 100);
                w.chance.push_back(100);
            }
            q.rows.push_back(w);
        }
        ps.push_back(q);
    };
    add(cur);
    for (int v = 0; v < NVAR; ++v)
        if (v != cur && !p.v[v].empty() && leadLength(p.v[v]) > 0) add(v);
    swtd::link::whole(xml, true, ps, parts);
    std::vector<int> taken;                                          /* (no grid can show it, or there is none: 8 variations) */
    for (int v = 0; v < 16; ++v) if (v >= NVAR || leadLength(p.v[v]) == 0) taken.push_back(v);
    swtd::link::taken(xml, taken);
}

/* SWTD Link: a channel of one of the variations as the host has it now, or a variation copied with everything in it. Where the
   host's grid shows a step several times (a track of 12), the place that changed counts, and the others follow it. The accent
   belongs to the whole step here: it is set on the panel */
bool ToorProcessor::hostMessage(const juce::MidiMessage &m)
{
    int pn = 0, note = 0, len = 0;
    juce::uint8 vel[64], prob[64];
    const int kind = swtd::link::readHost(m, pn, note, len, vel, prob, 64);
    if (kind == 0 || pn >= NVAR)
        return true;
    const juce::SpinLock::ScopedTryLockType l(lock);
    if (!l.isLocked())
        return false;
    if (kind == 3) {
        if (note < NVAR)
            patUi.v[note] = patUi.v[pn];
    } else {
        Variation &v = patUi.v[pn];
        const Variation was = v;
        for (int t = 0; t < NTR; ++t)
            if (TR_NOTE[t] == note)
                for (int i = 0; i < len; ++i) {
                    const int k = i % juce::jmax(1, (int)was.last[t]);
                    if ((was.s[t][k].on != 0) != (vel[i] > 0)) v.s[t][k].on = vel[i] > 0 ? 1 : 0;
                }
    }
    engine->pat = patUi;
    patVersionEngine = patVersion.fetch_add(1) + 1;
    return true;
}

void ToorProcessor::handleMidi(const juce::MidiMessage &m, bool isPlaying)
{
    if (m.isSysEx()) {
        if (!hostMessage(m))
            lateRows.addEvent(m, 0);
        return;
    }
    if (engine->led && m.isNoteOn())
        for (int t = 0; t < NTR; ++t)
            if (m.getNoteNumber() == TR_NOTE[t] && engine->hostHit(t, m.getChannel() - 1, ppqNow))
                return;
    if (m.isController() && m.getControllerNumber() == 74) {
        /* (CC 74 moves the analog filter around where its knob stands: it never takes the knob away) */
        ccFilter = ((float)m.getControllerValue() - 64.0f) / 64.0f;
        return;
    }
    if (!m.isNoteOn())
        return;
    const int note = m.getNoteNumber();
    for (int t = 0; t < NTR; ++t) {
        /* (the drum map's neighbours too: 35 a kick, 40 a snare, 43/47/48/50 toms, 44 a pedal hat, 57 a crash, 59 a ride) */
        bool match = note == TR_NOTE[t] || (t == T_BD && note == 35) || (t == T_SD && note == 40) ||
                     (t == T_LT && (note == 43 || note == 47)) || (t == T_HT && (note == 48 || note == 50)) ||
                     (t == T_CH && note == 44) || (t == T_CC && note == 57) || (t == T_RC && note == 59);
        if (match) {
            engine->hit(t, (float)m.getVelocity() / 127.0f);
            if (isPlaying && instRec.load())
                recordHit(t);
        }
    }
}

void ToorProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    Engine &e = *engine;
    for (int p = 0; p < numParams(); ++p)
        e.setParam(p, params[(size_t)p]->getValue());

    /* the clock: the host's while it plays; else its own (the host's tempo if it has one) */
    Transport t;
    double bpm = bpmOf(value(gidx(G_TEMPO)));
    bool hostPlay = false;
    double hostPpq = 0.0;
    bool hostTells = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostPlay = pos->getIsPlaying();
            if (auto b = pos->getBpm())   /* playing with the host: always its tempo; stopped: ours once it was tapped or turned */
                if (wrapperType != wrapperType_Standalone && (hostPlay || !ownTempo.load()))
                    bpm = *b;
            if (auto q = pos->getPpqPosition())
                hostPpq = *q, hostTells = true;
        }
    if (wrapperType == wrapperType_Standalone)
        hostPlay = false;
    e.led = beat.load() && hostPlay;             /* (linked and the DAW stands: KICK OFF plays the own pattern, to try things) */
    if (dawMode.load()) {                        /* (DAW: the sequencer quiet, the notes play the channels) */
        hostPlay = false;
        internalPlay.store(false);
    }
    const double len = juce::jmax(0.0, juce::jlimit(20.0, 400.0, bpm)) / 60.0 / getSampleRate() * n;   /* this block, in beats */
    if (hostPlay) {
        t.playing = true;
        clock.block(hostTells, hostPpq, len, n / (0.05 * getSampleRate()));
        if (clock.jumped)
            e.rebase(clock.lap);
        t.ppq = clock.from;
        t.end = clock.to;
        internalPlay.store(false);
    } else if (internalPlay.load()) {
        if (!engineWasInternal)
            internalPpq = 0.0;
        t.playing = true;
        t.ppq = internalPpq;
        t.end = internalPpq + len;
    }
    if (!hostPlay)
        clock.stop();
    engineWasInternal = !hostPlay && internalPlay.load();
    t.bpm = juce::jlimit(20.0, 400.0, bpm);
    hostPlaying.store(hostPlay);
    bpmNow.store((float)t.bpm);
    ppqNow = t.ppq;

    /* the outputs: the mix, and the channels whose own output is on */
    float *L = buffer.getWritePointer(0);
    float *R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    /* (the channels' own outputs are written into our own memory first, and copied out at the end: some hosts hand
     * over unused outputs that share memory with others, or with the mix) */
    float *outs[2 * NTR] = {};
    float *hostOut[2 * NTR] = {};
    bool anyOut = false;
    if ((int)outScratch.size() < 2 * NTR * n)
        outScratch.assign((size_t)(2 * NTR * n), 0.0f);
    for (int tr_ = 0; tr_ < NTR; ++tr_) {
        auto *bus = getBus(false, 1 + tr_);
        if (bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() == 2) {
            int ch0 = getChannelIndexInProcessBlockBuffer(false, 1 + tr_, 0);
            if (ch0 >= 2 && ch0 + 1 < buffer.getNumChannels()) {
                for (int c = 0; c < 2; ++c) {
                    hostOut[2 * tr_ + c] = buffer.getWritePointer(ch0 + c);
                    outs[2 * tr_ + c] = outScratch.data() + (size_t)((2 * tr_ + c) * n);
                }
                anyOut = true;
            }
        }
    }
    const double spb = n > 0 && t.playing ? (t.end - t.ppq) / n : 0.0;
    auto beatAt = [&](int i) { return i >= n ? t.end : t.ppq + i * spb; };      /* (every seam has one value) */
    {
        const juce::SpinLock::ScopedTryLockType lk(lock);
        if (lk.isLocked()) {
            if (patVersionEngine != patVersion.load()) {
                patVersionEngine = patVersion.load();
                e.pat = patUi;
            }
            if (morphVersionEngine != morphVersion.load()) {
                morphVersionEngine = morphVersion.load();
                e.morphTarget = morphUi;
                e.morphSet = morphSet.load();
            }
        }
    }
    /* (a channel stays in the mix and its own output gets a copy: many hosts - Logic and every AU host, Bitwig - count
     * all outputs as on, routed or not, and the channels would vanish from the mix) - unless SEPARATE OUTS is on */
    e.outsAlsoMix = !(sepOuts != nullptr && sepOuts->load() >= 0.5f);
    e.curVar = curVar.load();
    if (fillOnce.exchange(false))
        e.fillOnce = true;
    {
        int a, cnt, b, m2;
        hitFifo.prepareToRead(hitFifo.getNumReady(), a, cnt, b, m2);
        for (int i = 0; i < cnt + m2; ++i) {
            const PadHit &h = i < cnt ? hits[(size_t)(a + i)] : hits[(size_t)(b + i - cnt)];
            e.hit(h.track, h.vel);
            if (t.playing && instRec.load())
                recordHit(h.track);
        }
        hitFifo.finishedRead(cnt + m2);
    }
    if (patVersionEngine == -1) {
        const juce::SpinLock::ScopedTryLockType lk(lock);
        if (lk.isLocked()) {
            patVersionEngine = patVersion.load();
            e.pat = patUi;
        }
    }
    if (!lateRows.isEmpty()) {
        juce::MidiBuffer again;
        again.swapWith(lateRows);
        for (const auto meta : again)
            handleMidi(meta.getMessage(), t.playing);
    }
    int at = 0;
    auto seg = [&](int from, int to) {
        if (to <= from)
            return;
        Transport s = t;
        s.ppq = beatAt(from);
        s.end = beatAt(to);
        float *o[2 * NTR];
        for (int i = 0; i < 2 * NTR; ++i)
            o[i] = outs[i] != nullptr ? outs[i] + from : nullptr;
        e.ccFilter = ccFilter;
        e.process(L + from, R ? R + from : nullptr, to - from, s, anyOut ? o : nullptr);
    };
    for (const auto meta : midi) {
        int pos = juce::jlimit(0, n, meta.samplePosition);
        if (pos > at) {
            seg(at, pos);
            at = pos;
        }
        ppqNow = beatAt(at);
        handleMidi(meta.getMessage(), t.playing);
    }
    seg(at, n);
    for (int i = 0; i < 2 * NTR; ++i)
        if (hostOut[i] != nullptr && hostOut[i] != L && hostOut[i] != R)
            std::memcpy(hostOut[i], outs[i], sizeof(float) * (size_t)n);
    if (t.playing && !hostPlay)
        internalPpq = t.end;
    if (R == nullptr && buffer.getNumChannels() < 2) {
        /* (a mono host: the mix as it is in L) */
    }
    /* what the panel shows */
    stepNow.store(e.stepNow.load());
    varNow.store(e.varNow.load());
    barNow.store(e.barNow.load());
    score.store(e.score.load());
    goalAt.store(e.goalAt.load());
    inFill.store(e.inFill.load());
    auto f = e.flash.exchange(0);
    auto now = toorclock::now();
    for (int i = 0; i < NTR; ++i) {
        if (f & (1u << i))
            flashUntil[i] = now + 90;
        level[i].store(e.level[i].load());
    }
    masterLevel.store(e.masterLevel.load());
}

/* ----------------------------------------------------------------------------- the project's state */
/* ---------------------------------------------------------------------------- the samples */
bool ToorProcessor::loadSample(int track, const juce::File &f)
{
    if (track < 0 || track >= NTR)
        return false;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(f.existsAsFile() ? fm.createReaderFor(f) : nullptr);
    if (r == nullptr || r->sampleRate <= 0.0 || r->lengthInSamples < 2) {
        if (!f.existsAsFile() && f.getFullPathName().isNotEmpty()) {
            samplePath[track] = f.getFullPathName();   /* (a project's sample that is gone: keep its path) */
            sampleMissing[track] = f.getFileName();
            engine->samples[track].store(nullptr, std::memory_order_release);
        }
        return false;
    }
    /* mono, at most 30 seconds, its peak at -2 dB so every sample sits like the circuits */
    const int n = (int)std::min<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 30.0));
    juce::AudioBuffer<float> b((int)r->numChannels, n);
    r->read(&b, 0, n, 0, true, true);
    auto sd = std::make_shared<SampleData>();
    sd->rate = (float)r->sampleRate;
    sd->name = f.getFileNameWithoutExtension().toStdString();
    sd->d.resize((size_t)n);
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        float x = 0.0f;
        for (int c = 0; c < b.getNumChannels(); ++c)
            x += b.getSample(c, i);
        x /= (float)b.getNumChannels();
        sd->d[(size_t)i] = x;
        peak = std::max(peak, std::fabs(x));
    }
    if (peak > 1e-5f)
        for (auto &x : sd->d)
            x *= 0.8f / peak;
    sampleStore.push_back(sd);
    engine->samples[track].store(sd.get(), std::memory_order_release);
    samplePath[track] = f.getFullPathName();
    sampleMissing[track] = {};
    return true;
}

void ToorProcessor::clearSample(int track)
{
    if (track < 0 || track >= NTR)
        return;
    engine->samples[track].store(nullptr, std::memory_order_release);
    samplePath[track] = {};
    sampleMissing[track] = {};
}

juce::String ToorProcessor::sampleName(int track) const
{
    if (track < 0 || track >= NTR || samplePath[track].isEmpty())
        return {};
    if (sampleMissing[track].isNotEmpty())
        return "(missing) " + sampleMissing[track];
    return juce::File(samplePath[track]).getFileNameWithoutExtension();
}

void ToorProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    if (juce::MessageManager::existsAndIsCurrentThread())
        stepSync.timerCallback();   /* (a step the host switched a moment ago is in the pattern before it is saved) */
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("pattern", juce::String(patternToString(pattern())));
    xml->setAttribute("variation", curVar.load());
    xml->setAttribute("preset", currentPreset.load());
    xml->setAttribute("mode", beat.load() ? "BEAT" : dawMode.load() ? "DAW" : "DAWLESS");
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("seq", seqOpen.load() ? 1 : 0);
    xml->setAttribute("uiScaleSet", uiScaleSet.load());
    xml->setAttribute("track", selTrack.load());
    xml->setAttribute("studio", studio.load());
    xml->setAttribute("ownTempo", ownTempo.load());
    for (int t = 0; t < NTR; ++t)
        if (samplePath[t].isNotEmpty())
            xml->setAttribute(juce::String("sample_") + TR_ID[t], samplePath[t]);
    {
        const juce::SpinLock::ScopedLockType l(lock);
        if (morphSet.load()) {
            juce::StringArray a;
            for (float v : morphUi)
                a.add(juce::String(v, 4));
            xml->setAttribute("morph", a.joinIntoString(","));
        }
    }
    {                                            /* SWTD Link: D4WN reads the voices and their knobs from here */
        static const char *const words[] = {"bd","sd","lt","ht","rs","hc","ch","oh","cc","rc"};
        std::vector<swtd::link::Voice> vs;
        for (int i = 0; i < NTR; ++i) {
            swtd::link::Voice v;
            v.name = TR_NAME[i];
            v.note = TR_NOTE[i];
            v.params = swtd::link::knobs(*this, juce::StringArray::fromTokens(words[i], " ", ""));
            vs.push_back(v);
        }
        swtd::link::write(*xml, vs, "mode", "BEAT");
        swtd::link::seqView(*xml, "seq", "1");
        writeLink(*xml);
    }
    copyXmlToBinary(*xml, destData);
}

void ToorProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Pattern p = patternFromString(xml->getStringAttribute("pattern").toStdString());
    int var = juce::jlimit(0, NVAR - 1, xml->getIntAttribute("variation", 0));
    if (xml->hasAttribute("uiScale")) {
        uiScale = (float)xml->getDoubleAttribute("uiScale", 0.7);
        seqOpen = xml->getBoolAttribute("seq", false);
        uiScaleSet = xml->getBoolAttribute("uiScaleSet", false);
    }
    selTrack = juce::jlimit(0, NTR - 1, xml->getIntAttribute("track", 0));
    studio = xml->getBoolAttribute("studio", false);
    ownTempo = xml->getBoolAttribute("ownTempo", false);
    juce::String morph = xml->getStringAttribute("morph");
    int pr = xml->getIntAttribute("preset", 0);
    dawMode = xml->getStringAttribute("mode", "DAWLESS") == "DAW";
    beat = xml->getStringAttribute("mode") == "BEAT";
    if (juce::MessageManager::existsAndIsCurrentThread())
        history.clear();
    xml->removeAttribute("mode");
    for (const char *a : {"pattern", "variation", "uiScale", "uiScaleSet", "track", "studio", "ownTempo", "morph", "preset"})
        xml->removeAttribute(a);
    for (int t = 0; t < NTR; ++t) {
        juce::String key = juce::String("sample_") + TR_ID[t], path = xml->getStringAttribute(key);
        xml->removeAttribute(key);
        if (path.isEmpty())
            clearSample(t);
        else if (path != samplePath[t] || engine->samples[t].load() == nullptr)
            loadSample(t, juce::File(path));
    }
    stepSync.quiet = true;   /* (the step switches saved with the project: the pattern is what counts) */
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    /* every parameter set to the value the project saved (also a switch the host had left between its positions) */
    for (int i = 0; i < numParams(); ++i) {
        auto node = apvts.state.getChildWithProperty("id", juce::String(tr::params()[(size_t)i].id));
        if (node.isValid() && node.hasProperty("value")) {
            float v = params[(size_t)i]->convertTo0to1((float)(double)node.getProperty("value"));
            if (std::fabs(params[(size_t)i]->getValue() - v) > 1e-6f)
                params[(size_t)i]->setValueNotifyingHost(v);
        }
    }
    /* the step and variation switches as the project saved them (they are not in the list above), and nothing
     * left over from before the load: the timer must not take them for a new edit or a change of variation */
    auto restore = [&](juce::RangedAudioParameter *rp) {
        if (rp == nullptr) return;
        auto node = apvts.state.getChildWithProperty("id", rp->paramID);
        if (node.isValid() && node.hasProperty("value")) {
            float v = rp->convertTo0to1((float)(double)node.getProperty("value"));
            if (std::fabs(rp->getValue() - v) > 1e-6f)
                rp->setValueNotifyingHost(v);
        }
    };
    for (int s = 0; s < NSTEP; ++s) { restore(stepParam[s]); stepWant[s].store(-1); }
    for (int k = 0; k < NVAR; ++k) restore(varParam[k]);
    varWant.store(-1);
    putPattern(p);
    curVar = var;
    stepSync.shownVar = var;
    stepSync.shownTrack = selTrack.load();
    {
        const juce::SpinLock::ScopedLockType l(lock);
        juce::StringArray a;
        a.addTokens(morph, ",", "");
        if (a.size() == numParams()) {
            for (int i = 0; i < numParams(); ++i)
                morphUi[(size_t)i] = juce::jlimit(0.0f, 1.0f, a[i].getFloatValue());
            morphSet = true;
        } else
            morphSet = false;
        morphVersion.fetch_add(1);
    }
    currentPreset = juce::jlimit(0, juce::jmax(0, getNumPrograms() - 1), pr);
    presetLoaded = valuesOf(currentPreset.load());
    presetPattern = patternOf(currentPreset.load());
    for (auto &w : stepWant)
        w.store(-1);
    stepSync.quiet = false;
}

/* ---------------------------------------------------------------------------------------- the stems --- */
swtd::stems::Job ToorProcessor::stemJob()
{
    swtd::stems::Job j;
    j.product = "T000R";
    j.bpm = bpmNow.load();
    int n = 0;
    {
        const juce::SpinLock::ScopedLockType l(lock);
        for (int v = 0; v < 8; ++v) n += (patUi.chain >> v) & 1;
    }
    j.beats = 4.0 * juce::jmax(1, n);          /* a variation: a bar */
    j.name = n > 1 ? juce::String("Chain") : "Variation " + juce::String::charToString((juce::juce_wchar)('A' + curVar.load()));
    return j;
}

void ToorProcessor::stemSetup(juce::AudioProcessor &copy, bool split)
{
    auto &c = static_cast<ToorProcessor &>(copy);
    c.beat = false;
    c.dawMode = false;
    c.curVar = curVar.load();
    if (auto *sep = c.separateOuts()) sep->setValueNotifyingHost(split ? 1.0f : 0.0f);
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new ToorProcessor(); }
