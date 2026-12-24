/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing - and the plugin's basics on
 * the way: it plays, its state (knobs, pattern, morph) is saved and loaded again, and nothing on the panel lies on top
 * of something else (the check lists every overlap; none: it passes). With a section prefix also every zoomable
 * section on its own, large (prefix-<n>.png).
 *   ToorShot out.png [scale] [preset] [sections-prefix] [studio] */
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "clocktest.h"
#include "../common/tools/link_test.h"
#include "../common/tools/undo_test.h"

/* the sequencer on a DAW's clock and on its own: every step once, a pattern change on its beat */
static int clockTest()
{
    return clocktest::run([](int blk, bool chain) {
        auto *p = new ToorProcessor();
        juce::ignoreUnused(chain);
        p->setPlayConfigDetails(0, p->getTotalNumOutputChannels(), 48000.0, blk);
        p->prepareToPlay(48000.0, blk);
        tr::Pattern a;
        for (int s = 0; s < 16; s += chain ? 4 : 1) a.v[0].s[0][s].on = a.v[1].s[1][s].on = 1;
        a.chain = chain ? 3 : 1;
        if (auto *sw = p->apvts.getParameter("swing")) sw->setValueNotifyingHost(0.0f);
        p->setPattern(a);
        clocktest::Rig r;
        r.p.reset(p);
        r.fired = [p](int i) { return p->firedNum(i); };
        r.play = [p] { p->setInternalPlay(true); };
        r.tempo = [p] { return (double)p->bpmNow.load(); };
        return r;
    }, true, false);
}

/* SWTD Link: led by a host = alone (its fills too); UNDO | REDO */
static int linkTest()
{
    auto make = [](int blk) -> std::unique_ptr<juce::AudioProcessor> {
        auto p = std::make_unique<ToorProcessor>();
        p->setPlayConfigDetails(0, p->getTotalNumOutputChannels(), 48000.0, blk);
        p->prepareToPlay(48000.0, blk);
        tr::Pattern a;
        auto &v = a.v[0];
        for (int s = 0; s < 16; s += 4) v.s[tr::T_BD][s].on = 1;
        v.s[tr::T_BD][10].on = 1; v.s[tr::T_BD][10].sub = 3;
        v.s[tr::T_SD][4].on = v.s[tr::T_SD][12].on = 1; v.s[tr::T_SD][12].nudge = 2;
        for (int s = 1; s < 16; s += 2) { v.s[tr::T_CH][s].on = 1; v.s[tr::T_CH][s].prob = (juce::uint8)(s % 4 == 1 ? 2 : 4); }
        v.last[tr::T_RS] = 12; v.s[tr::T_RS][3].on = 1;
        v.accent[4] = 1;
        p->setPattern(a);
        p->apvts.getParameter("swing")->setValueNotifyingHost(0.5f);
        p->param(tr::gidx(tr::G_FILL))->setValueNotifyingHost(0.5f);
        return p;
    };
    linktest::Machine m{make, [](juce::AudioProcessor &p, int i) { return (uint32_t)static_cast<ToorProcessor &>(p).firedNum(i); }, tr::NTR, "BEAT"};
    m.own = 16;
    int fails = linktest::run(m);
    auto ap = make(512);
    auto &p = static_cast<ToorProcessor &>(*ap);
    std::printf("(fills: %s)\n", p.param(tr::gidx(tr::G_FILL))->getCurrentValueAsText().toRawUTF8());
    return fails + undotest::run(p.history, p, [&](int s) { auto x = p.pattern(); x.v[2].s[0][s].on ^= 1; p.setPattern(x); },
                                 [&](int s) { return p.pattern().v[2].s[0][s].on != 0; });
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (std::getenv("SEQTEST") != nullptr)
        return clockTest() + linkTest();
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int preset = argc > 3 ? std::atoi(argv[3]) : 0;
    juce::String sections = argc > 4 ? argv[4] : "";
    bool studio = argc > 5 && juce::String(argv[5]) == "studio";
    int fails = 0;
    ToorProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 512);
    proc.prepareToPlay(48000.0, 512);
    proc.setCurrentProgram(preset);
    proc.setInternalPlay(true);
    juce::AudioBuffer<float> buf(2 * (1 + tr::NTR), 512);
    float peak = 0.0f;
    for (int b = 0; b < 400; b++) {
        juce::MidiBuffer m;
        if (b == 3)
            m.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8)120), 7);
        buf.clear();
        proc.processBlock(buf, m);
        peak = juce::jmax(peak, buf.getMagnitude(0, 512));
    }
    std::printf("processed: peak %.3f\n", peak);
    {
        /* STUDIO: a click lights an empty step, the TUNE strip of its row moves the knob, the accent lane toggles */
        ToorProcessor q;
        q.setPlayConfigDetails(0, 2, 48000.0, 512);
        q.prepareToPlay(48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> qe(q.createEditor());
        auto &st = dynamic_cast<ToorEditor *>(qe.get())->getStudio();
        const int cv = q.curVar.load();
        auto before = q.pattern();
        int s0 = 0;
        while (s0 < tr::NSTEP && before.v[cv].s[tr::T_SD][s0].on) ++s0;
        const float k = (float)st.getWidth() / 1600.0f;
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto t = juce::Time::getCurrentTime();
        auto ev = [&](juce::Point<float> p0, juce::ModifierKeys m) { return juce::MouseEvent(src, p0, m, 1.0f, 0, 0, 0, 0, &st, &st, t, p0, t, 1, false); };
        juce::ModifierKeys left(juce::ModifierKeys::leftButtonModifier), none;
        juce::Point<float> cell((166.0f + (float)s0 * 50.0f + 25.0f) * k, (70.0f + 52.0f * tr::T_SD + 26.0f) * k);
        st.mouseDown(ev(cell, left)); st.mouseUp(ev(cell, none));
        const float tune = q.param(tr::pidx(tr::T_SD, tr::TP_TUNE))->getValue();
        juce::Point<float> kn((990.0f + 39.0f) * k, (70.0f + 52.0f * tr::T_SD + 26.0f) * k);
        st.mouseDown(ev(kn, left)); st.mouseDrag(ev(kn.translated(-30.0f * k, 0.0f), left)); st.mouseUp(ev(kn.translated(-30.0f * k, 0.0f), none));
        auto after = q.pattern();
        const bool lit = after.v[cv].s[tr::T_SD][s0].on != 0;
        const bool moved = std::abs(q.param(tr::pidx(tr::T_SD, tr::TP_TUNE))->getValue() - tune) > 0.05f;
        std::printf("studio test: %s (lit %d, knob moved %d)\n", lit && moved ? "passed" : "FAILED", (int)lit, (int)moved);
        if (!(lit && moved))
            return 1;
    }
    if (juce::SystemStats::getEnvironmentVariable("TR_STUDIO", {}).isNotEmpty()) {   /* the picture of the STUDIO view */
        std::unique_ptr<juce::AudioProcessorEditor> se(proc.createEditor());
        se->setSize(trui::Panel::W, trui::Panel::H + 46);
        auto im = se->createComponentSnapshot(se->getLocalBounds(), true, 1.0f);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat().writeImageToStream(im, os);
        std::printf("%s: %d x %d\n", out.toRawUTF8(), im.getWidth(), im.getHeight());
        return 0;
    }
    if (std::getenv("STEPTEST") != nullptr) {
        /* the step switches: the host sets step 3, the panel sets step 5 */
        const int t = proc.selTrack.load(), var = proc.curVar.load();
        auto p0 = proc.pattern();
        p0.v[var].s[t][2] = tr::Step{};
        p0.v[var].s[t][4] = tr::Step{};
        proc.setPattern(p0);
        juce::Timer::callAfterDelay(150, [&proc] {
            proc.stepSwitch(2)->setValueNotifyingHost(1.0f);
            auto p = proc.pattern();
            p.v[proc.curVar.load()].s[proc.selTrack.load()][4].on = 1;
            proc.setPattern(p);
        });
        juce::Timer::callAfterDelay(500, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        auto p1 = proc.pattern();
        std::printf("steptest: step3 on %d (want 1), step5 param %.0f (want 1)\n", p1.v[var].s[t][2].on, proc.stepSwitch(4)->getValue());
        return 0;
    }
    if (std::getenv("REMOTETEST") != nullptr) {
        /* the phone remote: on, its link, then a few seconds for a phone (curl) to talk to it */
        bool on = proc.remote.setEnabled(true);
        std::printf("remote %s %s\n", on ? "on" : "OFF", proc.remote.url().toRawUTF8());
        std::fflush(stdout);
        juce::Timer::callAfterDelay(std::atoi(std::getenv("REMOTETEST")), [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        std::printf("after: variation %d, playing %d, swing %.2f\n", proc.curVar.load(), proc.playing() ? 1 : 0,
                    proc.value(tr::gidx(tr::G_SWING)));
        proc.remote.setEnabled(false);
        return 0;
    }
    if (peak < 0.05f || peak > 1.0f)
        ++fails;
    {
        /* the state: the pattern and a knob saved, loaded into a second plugin */
        ToorProcessor a;
        auto p = a.pattern();
        p.v[3].s[tr::T_CC][7].on = 1;
        p.v[3].s[tr::T_CC][7].sub = 3;
        p.chain = 0x09;
        a.setPattern(p);
        a.param(tr::pidx(tr::T_RS, tr::TP_MODEL))->setValueNotifyingHost(0.0f);
        a.storeMorph();
        juce::MemoryBlock mb;
        a.getStateInformation(mb);
        ToorProcessor b;
        b.param(tr::pidx(tr::T_RS, tr::TP_MODEL))->setValueNotifyingHost(1.0f);
        b.setStateInformation(mb.getData(), (int)mb.getSize());
        auto q = b.pattern();
        bool ok = q.v[3].s[tr::T_CC][7].on && q.v[3].s[tr::T_CC][7].sub == 3 && q.chain == 0x09 &&
                  b.param(tr::pidx(tr::T_RS, tr::TP_MODEL))->getValue() < 0.01f && b.morphStored();
        std::printf("state test: %s (%d bytes)\n", ok ? "passed" : "FAILED", (int)mb.getSize());
        fails += ok ? 0 : 1;
    }
    proc.studio = studio;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto *pe = dynamic_cast<ToorEditor *>(ed.get());
    ed->setSize((int)std::lround(trui::Panel::W * scale), (int)std::lround((trui::Panel::H + trui::Bar::H) * scale));
    if (pe != nullptr) {
        auto ov = pe->getPanel().overlaps();
        for (auto &o : ov)
            std::printf("overlap: %s\n", o.toRawUTF8());
        std::printf("overlap check: %s (%d)\n", ov.empty() ? "passed" : "FAILED", (int)ov.size());
        fails += ov.empty() ? 0 : 1;
        pe->getPanel().poll();
    }
    auto write = [](const juce::Image &img, const juce::String &name) {
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(name);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat().writeImageToStream(img, os);
        std::printf("wrote %s (%d x %d)\n", name.toRawUTF8(), img.getWidth(), img.getHeight());
    };
    juce::Image img(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true);
    {
        juce::Graphics g(img);
        ed->paintEntireComponent(g, true);
    }
    write(img, out);
    if (pe != nullptr && std::getenv("SECTIONS_JSON") != nullptr) {
        /* the sections in the picture's pixels (for the manual's crops) */
        juce::String j = "{\"sections\": [";
        bool first = true;
        for (auto &s : pe->getPanel().zoomSections()) {
            auto a = s.area.translated(0.0f, (float)trui::Bar::H) * scale, t = s.tab.translated(0.0f, (float)trui::Bar::H) * scale;
            j << (first ? "" : ", ") << "{\"area\": [" << a.getX() << ", " << a.getY() << ", " << a.getWidth() << ", " << a.getHeight()
              << "], \"tab\": [" << t.getX() << ", " << t.getY() << ", " << t.getWidth() << ", " << t.getHeight() << "]}";
            first = false;
        }
        j << "]}";
        juce::File(std::getenv("SECTIONS_JSON")).replaceWithText(j);
    }
    if (std::getenv("TIPALL") != nullptr) {
        /* every control's tooltip, and how many have the manual's line */
        juce::TooltipWindow *tw = nullptr;
        for (auto *k : ed->getChildren())
            if (auto *t = dynamic_cast<juce::TooltipWindow *>(k))
                tw = t;
        int all = 0, lined = 0;
        std::function<void(juce::Component &)> walk = [&](juce::Component &k) {
            for (auto *ch : k.getChildren()) {
                if (ch == tw || !ch->isVisible())
                    continue;
                auto t = tw != nullptr ? tw->getTipFor(*ch) : juce::String();
                if (t.isNotEmpty()) {
                    ++all;
                    if (t.containsChar('\n'))
                        ++lined;
                    else
                        std::printf("NO LINE: %s\n", t.toRawUTF8());
                }
                walk(*ch);
            }
        };
        walk(*ed);
        std::printf("TIPS %d with a line of %d\n", lined, all);
    }
    if (sections.isNotEmpty() && pe != nullptr) {
        /* every section, large: the editor drawn at 2.5x, each section cut out of it */
        const float big = 2.5f;
        ed->setSize((int)std::lround(trui::Panel::W * big), (int)std::lround((trui::Panel::H + trui::Bar::H) * big));
        juce::Image all(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true);
        {
            juce::Graphics g(all);
            ed->paintEntireComponent(g, true);
        }
        int i = 0;
        for (auto &s : pe->getPanel().zoomSections()) {
            auto r = s.area.expanded(6.0f).translated(0.0f, (float)trui::Bar::H) * big;
            write(all.getClippedImage(r.toNearestInt().getIntersection(all.getBounds())), sections + "-" + juce::String(i++) + ".png");
        }
    }
    return fails == 0 ? 0 : 1;
}
