#pragma once
#include "PluginProcessor.h"

namespace als
{
    const juce::Colour bg(0xff0d0e12), card(0xff171920), stroke(0xff262a35), accent(0xff7c5cff),
                       textHi(0xfff2f3f7), textLo(0xff8a8fa0), bad(0xffff5c6c);
}

/** Drag source: dragging from here starts a native Windows file drag (CF_HDROP) of the WAV. */
class DragPad : public juce::Component
{
public:
    std::function<juce::File()> getFile;

    DragPad() { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.f);
        const bool has = getFile && getFile().existsAsFile();
        g.setColour(has ? als::accent.withAlpha(0.18f) : als::card);
        g.fillRoundedRectangle(r, 10.f);
        g.setColour(has ? als::accent : als::stroke);
        g.drawRoundedRectangle(r, 10.f, 1.5f);
        g.setColour(has ? als::textHi : als::textLo);
        g.setFont(juce::FontOptions(14.f, juce::Font::bold));
        g.drawText(has ? "DRAG TO FL STUDIO  \xe2\x80\xa2  drop on the Playlist" : "DRAG TO FL STUDIO",
                   getLocalBounds().withTrimmedBottom(has ? 8 : 0), juce::Justification::centred);
        if (has)
        {
            g.setColour(als::textLo);
            g.setFont(juce::FontOptions(10.5f));
            g.drawText("right-click: show file in folder", getLocalBounds().withTrimmedTop(30),
                       juce::Justification::centred);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isRightButtonDown() && getFile && getFile().existsAsFile())
            getFile().revealToUser();   // fallback: open Explorer with the WAV selected
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragging || ! e.mods.isLeftButtonDown() || e.getDistanceFromDragStart() < 6) return;
        const auto f = getFile ? getFile() : juce::File();
        if (! f.existsAsFile()) return;

        dragging = true;
        juce::Component::SafePointer<DragPad> safe(this);
        juce::DragAndDropContainer::performExternalDragDropOfFiles(
            { f.getFullPathName() }, false, this, [safe] { if (safe != nullptr) safe->dragging = false; });
    }

private:
    bool dragging = false;
};

class AudioLinkEditor : public juce::AudioProcessorEditor, private juce::ChangeListener
{
public:
    explicit AudioLinkEditor(AudioLinkProcessor& p) : AudioProcessorEditor(&p), eng(p.engine)
    {
        setSize(560, 432);

        urlBox.setTextToShowWhenEmpty("Paste a YouTube or audio link...", als::textLo);
        urlBox.setFont(juce::Font(juce::FontOptions(14.f)));
        urlBox.setColour(juce::TextEditor::backgroundColourId, als::card);
        urlBox.setColour(juce::TextEditor::outlineColourId, als::stroke);
        urlBox.setColour(juce::TextEditor::focusedOutlineColourId, als::accent);
        urlBox.setColour(juce::TextEditor::textColourId, als::textHi);
        urlBox.setText(eng.url, false);
        urlBox.onReturnKey = [this] { startDownload(); };
        addAndMakeVisible(urlBox);

        // FL Studio may swallow Ctrl+V in plugin windows, so there is a PASTE button as well.
        pasteBtn.setButtonText("PASTE");
        pasteBtn.onClick = [this] { urlBox.setText(juce::SystemClipboard::getTextFromClipboard().trim(), false); };
        addAndMakeVisible(pasteBtn);

        downloadBtn.setButtonText("DOWNLOAD");
        downloadBtn.setColour(juce::TextButton::buttonColourId, als::accent);
        downloadBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        downloadBtn.onClick = [this] { startDownload(); };
        addAndMakeVisible(downloadBtn);

        qualityBox.addItem("16-bit / 44.1 kHz WAV", 1);
        qualityBox.addItem("24-bit / 44.1 kHz WAV", 2);
        qualityBox.addItem("24-bit / 48 kHz WAV", 3);
        qualityBox.setSelectedItemIndex(eng.quality, juce::dontSendNotification);
        qualityBox.onChange = [this] { eng.quality = qualityBox.getSelectedItemIndex(); };
        addAndMakeVisible(qualityBox);

        analyzeBtn.setButtonText("ANALYZE");
        analyzeBtn.onClick = [this] { eng.analyzeCurrent(); };
        addAndMakeVisible(analyzeBtn);

        for (auto* b : { &pasteBtn, &analyzeBtn })
        {
            b->setColour(juce::TextButton::buttonColourId, als::card);
            b->setColour(juce::TextButton::textColourOffId, als::textHi);
        }

        dragPad.getFile = [this] { return eng.info.file; };
        addAndMakeVisible(dragPad);

        eng.addChangeListener(this);
        refresh();
    }

    ~AudioLinkEditor() override { eng.removeChangeListener(this); }

    void resized() override
    {
        urlBox.setBounds(20, 52, 330, 38);
        pasteBtn.setBounds(356, 52, 70, 38);
        downloadBtn.setBounds(432, 52, 108, 38);
        qualityBox.setBounds(20, 98, 200, 28);
        analyzeBtn.setBounds(20, 326, 520, 32);
        dragPad.setBounds(20, 368, 520, 50);
    }

    void paint(juce::Graphics& g) override
    {
        using juce::Justification;
        g.fillAll(als::bg);

        g.setColour(als::accent);
        g.setFont(juce::FontOptions(13.f, juce::Font::bold));
        g.drawText("AUDIO LINK SAMPLER", 20, 14, 300, 24, Justification::left);

        // progress + status
        const auto track = juce::Rectangle<float>(232.f, 106.f, 308.f, 8.f);
        g.setColour(als::card);
        g.fillRoundedRectangle(track, 4.f);
        g.setColour(eng.status == Engine::Status::Error ? als::bad : als::accent);
        g.fillRoundedRectangle(track.withWidth(track.getWidth() * juce::jlimit(0.f, 1.f, eng.progress)), 4.f);
        g.setColour(eng.status == Engine::Status::Error ? als::bad : als::textLo);
        g.setFont(juce::FontOptions(12.f));
        g.drawText(eng.message, 20, 128, 520, 18, Justification::left, true);

        // file card
        auto fileCard = juce::Rectangle<float>(20.f, 152.f, 520.f, 48.f);
        g.setColour(als::card);
        g.fillRoundedRectangle(fileCard, 10.f);
        const auto& inf = eng.info;
        g.setColour(als::textHi);
        g.setFont(juce::FontOptions(14.f, juce::Font::bold));
        g.drawText(inf.file.existsAsFile() ? inf.name : "No audio loaded", 34, 156, 492, 22, Justification::left, true);
        g.setColour(als::textLo);
        g.setFont(juce::FontOptions(12.f));
        g.drawText(inf.file.existsAsFile()
                       ? "Duration " + formatDuration(inf.durationSec) + "   \xe2\x80\xa2   "
                             + juce::String(inf.sampleRate / 1000.0, 1) + " kHz   \xe2\x80\xa2   "
                             + juce::String(inf.bits) + "-bit WAV"
                       : "Download a link to get started",
                   34, 178, 492, 18, Justification::left, true);

        // BPM / KEY cards
        const auto& a = inf.analysis;
        const bool has = a.ok;
        auto bpmCard = juce::Rectangle<float>(20.f, 210.f, 255.f, 106.f);
        auto keyCard = juce::Rectangle<float>(285.f, 210.f, 255.f, 106.f);
        g.setColour(als::card);
        g.fillRoundedRectangle(bpmCard, 10.f);
        g.fillRoundedRectangle(keyCard, 10.f);

        g.setColour(als::textLo);
        g.setFont(juce::FontOptions(11.f, juce::Font::bold));
        g.drawText("BPM", bpmCard.toNearestInt().withTrimmedLeft(14).withHeight(26), Justification::centredLeft);
        g.drawText("KEY", keyCard.toNearestInt().withTrimmedLeft(14).withHeight(26), Justification::centredLeft);

        g.setColour(als::textHi);
        g.setFont(juce::FontOptions(54.f, juce::Font::bold));
        const juce::String bpmText = (has && a.bpm > 0.0) ? juce::String(a.bpm, a.bpm == std::floor(a.bpm) ? 0 : 1) : "--";
        g.drawText(bpmText, bpmCard.toNearestInt().withTrimmedTop(22).withHeight(60), Justification::centred);
        g.setFont(juce::FontOptions(38.f, juce::Font::bold));
        g.drawText(has ? a.keyName() : "--", keyCard.toNearestInt().withTrimmedTop(22).withHeight(60), Justification::centred);

        g.setColour(als::textLo);
        g.setFont(juce::FontOptions(11.f));
        g.drawText(has && a.bpm > 0.0 ? "Confidence " + juce::String((int) std::round(a.bpmConfidence * 100)) + "%" : "",
                   bpmCard.toNearestInt().withTrimmedTop(82), Justification::centred);
        g.drawText(has && a.keyIndex >= 0 ? "SCALE: " + a.scaleName() + "   \xe2\x80\xa2   Confidence "
                                                + juce::String((int) std::round(a.keyConfidence * 100)) + "%"
                                          : "",
                   keyCard.toNearestInt().withTrimmedTop(82), Justification::centred);
    }

private:
    Engine& eng;
    juce::TextEditor urlBox;
    juce::TextButton pasteBtn, downloadBtn, analyzeBtn;
    juce::ComboBox qualityBox;
    DragPad dragPad;

    static juce::String formatDuration(double s)
    {
        const int t = (int) std::round(s);
        return juce::String(t / 60) + ":" + juce::String(t % 60).paddedLeft('0', 2);
    }

    void startDownload() { eng.startDownload(urlBox.getText(), qualityBox.getSelectedItemIndex()); }

    void refresh()
    {
        const bool busy = eng.isBusy();
        downloadBtn.setEnabled(! busy);
        analyzeBtn.setEnabled(! busy && eng.info.file.existsAsFile());
        dragPad.repaint();
        repaint();
    }

    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioLinkEditor)
};
