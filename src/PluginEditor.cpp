/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
#include "PluginEditor.h"
#include "WindowSize.h"

namespace trui
{
namespace
{
const juce::Colour YELLOW(0xffd4e2ee), AMBER(0xff84ff40);
}

juce::Rectangle<float> Bar::box(int b) const
{
    static const float X[NB][2] = {{14, 40}, {60, 40}, {110, 340}, {462, 86}, {1486, 46}, {1540, 46}, {1146, 106}, {562, 76}, {644, 76}};
    return {X[b][0], 7.0f, X[b][1], (float)H - 14.0f};
}

void Bar::timerCallback()
{
    int n = proc.getCurrentProgram();
    auto t = juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(n) + (proc.presetEdited() ? "  *" : "");
    if (t != shown || seenVersion != proc.history.version) {
        seenVersion = proc.history.version;
        shown = t;
        repaint();
    }
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff24223a), 0, 0, juce::Colour(0xff121020), 0, (float)H, false));
    g.fillAll();
    g.setColour(juce::Colour(0xff080706));
    g.fillRect(0.0f, (float)H - 2.0f, (float)getWidth(), 2.0f);
    auto mouse = getMouseXYRelative().toFloat();
    for (int b = 0; b < NB; ++b) {
        auto r = box(b);
        bool over = isMouseOver() && r.contains(mouse);
        if (b == B_PRESET) {
            /* the preset: an LED window; a click lists them all */
            g.setColour(juce::Colour(0xff0b0806));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colour(over ? 0xff6a5a40 : 0xff3c3428));
            g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.2f);
            g.setColour(AMBER);
            g.setFont(font(19.0f, true));
            g.drawFittedText(shown, r.reduced(14, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(AMBER.darker(0.5f));
            g.setFont(font(15.0f, true));
            g.drawText(juce::String::fromUTF8("\xe2\x96\xbe"), r.removeFromRight(28.0f), juce::Justification::centred);
            continue;
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff4a4640 : 0xff3a3732), r.getX(), r.getY(),
                                               juce::Colour(over ? 0xff34312c : 0xff272521), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0x30ffffff));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 4, r.getRight() - 4);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffeae2d2));
        g.setFont(font(17.0f, true));
        juce::String t = b == B_PREV ? juce::String::fromUTF8("\xe2\x97\x80") : b == B_NEXT ? juce::String::fromUTF8("\xe2\x96\xb6")
                         : b == B_SAVE ? "SAVE" : b == B_UNDO ? "UNDO" : b == B_REDO ? "REDO" : b == B_SMALLER ? "A-" : b == B_BIGGER ? "A+" : (studio ? "PANEL" : "SEQ");
        if ((b == B_UNDO && !proc.history.canUndo()) || (b == B_REDO && !proc.history.canRedo()))
            g.setColour(juce::Colour(0xff7a746a));
        g.drawFittedText(t, r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    g.setColour(YELLOW);
    g.setFont(font(15.0f, true));
    if (auto *ed = getParentComponent(); ed == nullptr || ed->getWidth() >= 1000)   /* (a small window: the cup needs the room) */
        g.drawText("SIZE", juce::Rectangle<float>(1410, 0, 66, (float)H), juce::Justification::centredRight);
    g.setColour(juce::Colour(0xff8f8676));
    g.setFont(font(13.0f, false));
    g.drawFittedText(proc.seqOpen.load() ? juce::String::fromUTF8("right-click a step: hold it  \xc2\xb7  right-click a knob: MIDI learn") : juce::String::fromUTF8("click a section's name: zoom  \xc2\xb7  right-click a knob: MIDI learn"), juce::Rectangle<float>(736, 0, 306, (float)H).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

juce::String Bar::tipAt(juce::Point<int> pt) const
{
    return box(B_UNDO).contains(pt.toFloat()) ? "BAR UNDO" : box(B_REDO).contains(pt.toFloat()) ? "BAR REDO" : "";
}

void Bar::presetMenu()
{
    juce::PopupMenu m;
    int cur = proc.getCurrentProgram();
    const int nf = proc.numFactory();
    m.addSectionHeader("FACTORY PRESETS");
    for (int i = 0; i < nf; ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addSectionHeader("YOUR PRESETS");
    if (proc.numUser() == 0)
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    for (int i = 0; i < proc.numUser(); ++i) {
        int n = nf + i;
        m.addItem(1 + n, juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.userPresetName(i), true, cur == n);
    }
    m.addSeparator();
    m.addItem(10000, "Open the presets folder");
    m.addItem(10001, "Read the presets folder again");
    m.addSeparator();
    auto *so = proc.separateOuts();
    m.addItem(10002, "Separate outs (routed channels leave the stereo mix)", true, so != nullptr && so->getValue() >= 0.5f);
    m.addItem(10003, "DAW mode (the sequencer stays quiet, the DAW plays the notes)", true, proc.dawMode.load() || proc.beat.load());
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_PRESET).toNearestInt())),
                    [this, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
                        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
                        if (r == 10000) {
                            auto f = ToorProcessor::presetFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        } else if (r == 10001)
                            proc.loadUserPresets();
                        else if (r == 10002) {
                            if (auto *p = proc.separateOuts())
                                p->setValueNotifyingHost(p->getValue() >= 0.5f ? 0.0f : 1.0f);
                        }
                        else if (r == 10003)
                            { proc.dawMode = !(proc.dawMode.load() || proc.beat.load()); proc.beat = false; }
                        else if (r >= 1)
                            proc.setCurrentProgram(r - 1);
                        timerCallback();
                    });
}

void Bar::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE PRESET", "The kit and its pattern, as your own preset:", juce::MessageBoxIconType::NoIcon);
    juce::String suggest = proc.getProgramName(proc.getCurrentProgram());
    dialog->addTextEditor("name", suggest.startsWith("MY ") ? suggest : "MY " + suggest, "Name");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Bar> sp(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this, sp](int r) {
        juce::String name = dialog ? dialog->getTextEditorContents("name") : juce::String();
        if (dialog)
            dialog->setVisible(false);                   /* (the window stays alive after the modal ends: hide it) */
        juce::MessageManager::callAsync([sp] { if (sp) sp->dialog.reset(); });
        if (r == 1) {
            if (proc.savePreset(name) < 0)
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "SAVE PRESET",
                                                       "Could not write into " + ToorProcessor::presetFolder().getFullPathName());
        }
        timerCallback();
    }), false);
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    int b = -1;
    for (int i = 0; i < NB; ++i)
        if (box(i).contains(e.position))
            b = i;
    int n = proc.getNumPrograms();
    switch (b) {
    case B_PREV: proc.setCurrentProgram((proc.getCurrentProgram() + n - 1) % n); break;
    case B_NEXT: proc.setCurrentProgram((proc.getCurrentProgram() + 1) % n); break;
    case B_PRESET: presetMenu(); break;
    case B_SAVE: saveDialog(); break;
    case B_UNDO: proc.history.undo(); break;
    case B_REDO: proc.history.redo(); break;
    case B_SMALLER: if (onSize) onSize(-0.1f); break;
    case B_BIGGER: if (onSize) onSize(0.1f); break;
    case B_STUDIO: studio = !studio; repaint(); if (onStudio) onStudio(); break;
    default: break;
    }
    timerCallback();
    repaint();
}
} // namespace trui

ToorEditor::ToorEditor(ToorProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    setWantsKeyboardFocus(true);
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)trui::Panel::W, (float)trui::Panel::H, juce::Colour(0xffa8161a),
                                           juce::Colour(0xff0b0a12), &panel.sharp);
    zoom->setSections(panel.zoomSections());
    holder.addChildComponent(studio);
    studio.onSample = [this](int t) { panel.chooseSample(t); };   /* SAMPLE in the SEQ view: the panel's file chooser */
    bar.onStudio = [this] {
        studio.setVisible(bar.studio);
        panel.setVisible(!bar.studio);
        if (bar.studio) studio.grabKeyboardFocus();
        proc.seqOpen = bar.studio;   /* it opens again where it was left */
    };
    if (proc.seqOpen.load()) { bar.studio = true; bar.onStudio(); }
    if (std::getenv("TR_STUDIO") != nullptr) {   /* (the snapshot tool's: the STUDIO view, a step held) */
        bar.studio = true;
        bar.onStudio();
        if (auto *pk = std::getenv("TR_PICK")) {
            auto a = juce::StringArray::fromTokens(pk, ",", "");
            if (a.size() == 2) studio.hold(a[0].getIntValue(), a[1].getIntValue());
        }
    }
    const double W = trui::Panel::W, H = trui::Panel::H + trui::Bar::H;
    /* as large as fits the screen at most */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the size it was left at - read before the limits below resize the empty window; a new instance: the size last
     * used anywhere */
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    double s = keptSet ? kept : winsize::last(juce::jmin(1.0, fit * 0.72));
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        double sc = juce::jlimit(0.4, fit, (double)getWidth() / trui::Panel::W + d);
        setSize((int)std::lround(trui::Panel::W * sc), (int)std::lround((trui::Panel::H + trui::Bar::H) * sc));
    };
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("T000R!"));
    addAndMakeVisible(help);
    help.place(0.8698f, 0.023f, 0.016f);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        swtd::Found f;
        if (&c == &bar) { f.label = bar.tipAt(pt); return f; }
        juce::String l; f.param = trui::Panel::tipParam(c, l); f.label = l;
        return f;
    });
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on, HiDPI included */
}

ToorEditor::~ToorEditor()
{
    /* (the size, once more on closing: the next instance opens as large as this one was left) */
    winsize::remember((double)proc.uiScale.load());
}

void ToorEditor::resized()
{
    help.place(0.8698f, 0.023f, 0.016f);
    float s = (float)getWidth() / (float)trui::Panel::W;
    int barH = (int)std::lround(trui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, trui::Panel::W, trui::Bar::H);
    holder.setBounds(0, barH, getWidth(), juce::jmax(1, getHeight() - barH));
    panel.setBounds(0, 0, trui::Panel::W, trui::Panel::H);
    if (zoom)
        zoom->resized();
    studio.setBounds(0, 0, trui::Panel::W, trui::Panel::H);
    studio.setTransform(juce::AffineTransform::scale((float)getWidth() / (float)trui::Panel::W));
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember((double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<trui::Shared> r0;
};

} // namespace

juce::AudioProcessorEditor *ToorProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new ToorEditor(*this); }
