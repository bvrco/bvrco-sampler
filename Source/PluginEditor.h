#pragma once
#include "PluginProcessor.h"
#include "BvrcoLookAndFeel.h"

/** Drag source: dragging from here starts a native Windows file drag (CF_HDROP) of the WAV. */
class DragPad : public juce::Component
{
public:
    std::function<juce::File()> getFile;

    DragPad() { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }

    void paint(juce::Graphics& g) override
    {
        using juce::Justification;
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        const bool has = getFile && getFile().existsAsFile();
        const bool over = isMouseOver() && has;

        if (has)
        {
            // solid red block with diagonal hatch, like a "drag me" handle
            g.setColour(over ? bvr::redHot : bvr::red);
            g.fillRoundedRectangle(r, 3.f);

            g.saveState();
            juce::Path clip;
            clip.addRoundedRectangle(r, 3.f);
            g.reduceClipRegion(clip);
            g.setColour(juce::Colours::black.withAlpha(0.10f));
            for (float x = -r.getHeight(); x < r.getRight(); x += 10.f)
                g.drawLine(x, r.getBottom(), x + r.getHeight(), r.getY(), 3.f);
            g.restoreState();

            // grip dots on the left
            g.setColour(juce::Colours::black.withAlpha(0.35f));
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 2; ++col)
                    g.fillEllipse(18.f + (float) col * 6.f, r.getCentreY() - 8.f + (float) row * 6.f, 3.f, 3.f);

            g.setColour(bvr::textHi);
            g.setFont(bvr::display(19.f));
            g.drawText("DRAG TO FL STUDIO", 40, 0, getWidth() - 80, getHeight() - 14, Justification::centredLeft);
            g.setColour(bvr::textHi.withAlpha(0.75f));
            g.setFont(bvr::label(10.f, 0.08f));
            g.drawText("DROP ON THE PLAYLIST  /  RIGHT-CLICK: SHOW IN FOLDER", 40, getHeight() - 30, getWidth() - 80, 18,
                       Justification::centredLeft);

            // arrow ↗
            const float ax = r.getRight() - 30.f, ay = r.getCentreY();
            juce::Path a;
            a.startNewSubPath(ax - 7.f, ay + 7.f); a.lineTo(ax + 7.f, ay - 7.f);
            a.startNewSubPath(ax - 3.f, ay - 7.f); a.lineTo(ax + 7.f, ay - 7.f); a.lineTo(ax + 7.f, ay + 3.f);
            g.setColour(bvr::textHi);
            g.strokePath(a, juce::PathStrokeType(2.f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        }
        else
        {
            g.setColour(bvr::panel);
            g.fillRoundedRectangle(r, 3.f);
            juce::Path border, dashed;
            border.addRoundedRectangle(r, 3.f);
            const float dash[] = { 5.f, 4.f };
            juce::PathStrokeType(1.f).createDashedStroke(dashed, border, dash, 2);
            g.setColour(bvr::line.brighter(0.2f));
            g.fillPath(dashed);

            g.setColour(bvr::textLo);
            g.setFont(bvr::label(11.5f));
            g.drawText("DRAG TO FL STUDIO", getLocalBounds().withTrimmedBottom(14), Justification::centred);
            g.setFont(bvr::label(9.5f, 0.06f));
            g.drawText("DOWNLOAD SOMETHING FIRST", getLocalBounds().withTrimmedTop(22), Justification::centred);
        }
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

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
    static constexpr int W = 600, H = 600, M = 24;   // size + side margin

    explicit AudioLinkEditor(AudioLinkProcessor& p) : AudioProcessorEditor(&p), eng(p.engine)
    {
        setLookAndFeel(&lnf);
        setSize(W, H);

        urlBox.setTextToShowWhenEmpty("Paste a YouTube or audio link...", bvr::textLo);
        urlBox.setFont(bvr::body(14.5f));
        urlBox.setIndents(12, 0);
        urlBox.setJustification(juce::Justification::centredLeft);
        urlBox.setText(eng.url, false);
        urlBox.onReturnKey = [this] { startDownload(); };
        addAndMakeVisible(urlBox);

        // FL Studio may swallow Ctrl+V in plugin windows, so there is a PASTE button as well.
        pasteBtn.setButtonText("PASTE");
        pasteBtn.onClick = [this] { urlBox.setText(juce::SystemClipboard::getTextFromClipboard().trim(), false); };
        addAndMakeVisible(pasteBtn);

        downloadBtn.setButtonText("DOWNLOAD");
        downloadBtn.getProperties().set("primary", true);
        downloadBtn.setColour(juce::TextButton::buttonColourId, bvr::red);
        downloadBtn.onClick = [this] { startDownload(); };
        addAndMakeVisible(downloadBtn);

        qualityBox.addItem("16-bit / 44.1 kHz WAV", 1);
        qualityBox.addItem("24-bit / 44.1 kHz WAV", 2);
        qualityBox.addItem("24-bit / 48 kHz WAV", 3);
        qualityBox.setSelectedItemIndex(eng.quality, juce::dontSendNotification);
        qualityBox.onChange = [this] { eng.quality = qualityBox.getSelectedItemIndex(); };
        addAndMakeVisible(qualityBox);

        analyzeBtn.setButtonText("RE-ANALYZE");
        analyzeBtn.onClick = [this] { eng.analyzeCurrent(); };
        addAndMakeVisible(analyzeBtn);

        dragPad.getFile = [this] { return eng.info.file; };
        addAndMakeVisible(dragPad);

        eng.addChangeListener(this);
        refresh();
    }

    ~AudioLinkEditor() override
    {
        eng.removeChangeListener(this);
        setLookAndFeel(nullptr);
    }

    void resized() override
    {
        urlBox.setBounds(M, 96, 336, 42);
        pasteBtn.setBounds(M + 344, 96, 82, 42);
        downloadBtn.setBounds(W - M - 110, 96, 110, 42);
        qualityBox.setBounds(M, 148, 210, 30);
        analyzeBtn.setBounds(W - M - 108, 300, 108, 24);
        dragPad.setBounds(M, 496, W - 2 * M, 62);
    }

    void paint(juce::Graphics& g) override
    {
        using juce::Justification;
        g.fillAll(bvr::bg);
        paintHeader(g);

        // ---------------- 01 — LINK ----------------
        sectionLabel(g, "01", "SOURCE LINK", 72);

        const bool err = eng.status == Engine::Status::Error;
        const float pct = juce::jlimit(0.f, 1.f, eng.progress);
        const auto track = juce::Rectangle<float>((float) M + 226.f, 161.f, (float) W - 2.f * M - 226.f, 4.f);
        g.setColour(bvr::panel);
        g.fillRect(track);
        g.setColour(err ? bvr::redHot : bvr::red);
        g.fillRect(track.withWidth(track.getWidth() * pct));
        if (eng.isBusy() && pct > 0.f)   // glowing head of the progress bar
        {
            g.setColour(bvr::redHot.withAlpha(0.35f));
            g.fillRect(juce::Rectangle<float>(track.getX() + track.getWidth() * pct - 2.f, track.getY() - 3.f, 4.f, 10.f));
        }

        g.setColour(err ? bvr::redHot : bvr::textMid);
        g.setFont(bvr::mono(11.5f));
        g.drawText((err ? "! " : "> ") + eng.message, M, 186, W - 2 * M, 18, Justification::centredLeft, true);

        // ---------------- 02 — AUDIO ----------------
        sectionLabel(g, "02", "AUDIO FILE", 216);
        const auto& inf = eng.info;
        const bool loaded = inf.file.existsAsFile();
        auto fileCard = juce::Rectangle<int>(M, 234, W - 2 * M, 56);
        card(g, fileCard);
        g.setColour(loaded ? bvr::red : bvr::line);
        g.fillRect(fileCard.getX(), fileCard.getY(), 3, fileCard.getHeight());

        g.setColour(loaded ? bvr::textHi : bvr::textLo);
        g.setFont(bvr::display(16.f, 0.f));
        g.drawText(loaded ? inf.name : "No audio loaded", fileCard.getX() + 18, fileCard.getY() + 8,
                   fileCard.getWidth() - 36, 22, Justification::centredLeft, true);
        g.setColour(bvr::textLo);
        g.setFont(bvr::label(10.f, 0.08f));
        g.drawText(loaded ? formatDuration(inf.durationSec) + "   /   " + juce::String(inf.sampleRate / 1000.0, 1)
                                + " KHZ   /   " + juce::String(inf.bits) + "-BIT WAV"
                          : "PASTE A LINK AND HIT DOWNLOAD TO GET STARTED",
                   fileCard.getX() + 18, fileCard.getY() + 32, fileCard.getWidth() - 36, 16, Justification::centredLeft, true);

        // ---------------- 03 — ANALYSIS ----------------
        sectionLabel(g, "03", "ANALYSIS", 306, W - M - 108 - 12);
        const auto& a = inf.analysis;
        const bool hasBpm = a.ok && a.bpm > 0.0, hasKey = a.ok && a.keyIndex >= 0;
        const int cw = (W - 2 * M - 10) / 2;
        auto bpmCard = juce::Rectangle<int>(M, 332, cw, 128);
        auto keyCard = juce::Rectangle<int>(M + cw + 10, 332, cw, 128);
        card(g, bpmCard);
        card(g, keyCard);

        cardCaption(g, bpmCard, "BPM");
        cardCaption(g, keyCard, "KEY");

        // big values
        g.setColour(hasBpm ? bvr::textHi : bvr::line.brighter(0.4f));
        g.setFont(bvr::display(60.f, -0.03f));
        const juce::String bpmText = hasBpm ? juce::String(a.bpm, a.bpm == std::floor(a.bpm) ? 0 : 1) : "--";
        g.drawText(bpmText, bpmCard.getX() + 16, bpmCard.getY() + 28, cw - 32, 62, Justification::centredLeft);

        static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const juce::String note = hasKey ? juce::String(notes[a.keyIndex]) : "--";
        g.setColour(hasKey ? bvr::textHi : bvr::line.brighter(0.4f));
        g.setFont(bvr::display(60.f, -0.03f));
        const int noteW = juce::GlyphArrangement::getStringWidthInt(bvr::display(60.f, -0.03f), note);
        g.drawText(note, keyCard.getX() + 16, keyCard.getY() + 28, cw - 32, 62, Justification::centredLeft);
        if (hasKey)
        {
            g.setColour(bvr::red);
            g.setFont(bvr::display(20.f, 0.f));
            g.drawText(a.minor ? "minor" : "major", keyCard.getX() + 16 + noteW + 8, keyCard.getY() + 56, 90, 28,
                       Justification::centredLeft);
        }

        confidenceMeter(g, bpmCard, hasBpm, a.bpmConfidence);
        confidenceMeter(g, keyCard, hasKey, a.keyConfidence);

        // ---------------- 04 — EXPORT ----------------
        sectionLabel(g, "04", "EXPORT", 472);

        // ---------------- footer ----------------
        g.setColour(bvr::line);
        g.fillRect(M, H - 30, W - 2 * M, 1);
        g.setColour(bvr::textLo);
        g.setFont(bvr::label(9.f, 0.1f));
        g.drawText(juce::CharPointer_UTF8("\xc2\xa9 2026 BVRCO  \xe2\x80\x94  TODOS LOS DERECHOS RESERVADOS"),
                   M, H - 24, 340, 16, Justification::centredLeft);
        g.drawText("BVRCO.NETLIFY.APP", W - M - 200, H - 24, 200, 16, Justification::centredRight);
    }

private:
    BvrcoLookAndFeel lnf;   // declared first so it outlives the child components
    Engine& eng;
    juce::TextEditor urlBox;
    juce::TextButton pasteBtn, downloadBtn, analyzeBtn;
    juce::ComboBox qualityBox;
    DragPad dragPad;

    void paintHeader(juce::Graphics& g)
    {
        using juce::Justification;
        // logo: ◆bvrco
        bvr::drawDiamond(g, { (float) M + 7.f, 30.f }, 7.f, bvr::red);
        g.setColour(bvr::textHi);
        g.setFont(bvr::display(26.f, -0.02f));
        g.drawText("bvrco", M + 18, 12, 90, 34, Justification::centredLeft);

        const int logoW = juce::GlyphArrangement::getStringWidthInt(bvr::display(26.f, -0.02f), "bvrco");
        const int sx = M + 18 + logoW + 12;
        g.setColour(bvr::line);
        g.fillRect(sx, 19, 1, 22);
        g.setColour(bvr::red);
        g.setFont(bvr::label(12.f, 0.3f));
        g.drawText("SAMPLER", sx + 12, 12, 120, 34, Justification::centredLeft);

        // right: status pill
        const auto [txt, col] = statusTag();
        g.setFont(bvr::label(9.5f, 0.14f));
        const int tw = juce::GlyphArrangement::getStringWidthInt(bvr::label(9.5f, 0.14f), txt) + 30;
        auto pill = juce::Rectangle<float>((float) (W - M - tw), 18.f, (float) tw, 24.f);
        g.setColour(bvr::line);
        g.drawRoundedRectangle(pill, 12.f, 1.f);
        g.setColour(col);
        g.fillEllipse(pill.getX() + 11.f, pill.getCentreY() - 3.f, 6.f, 6.f);
        g.setColour(bvr::textMid);
        g.drawText(txt, pill.toNearestInt().withTrimmedLeft(22).withTrimmedRight(8), Justification::centredLeft);

        g.setColour(bvr::textLo);
        g.setFont(bvr::label(9.f, 0.12f));
        g.drawText("BVRCO / AUDIO LAB", W - M - tw - 150, 18, 138, 24, Justification::centredRight);

        // divider with red accent segment
        g.setColour(bvr::line);
        g.fillRect(0, 58, W, 1);
        g.setColour(bvr::red);
        g.fillRect(M, 57, 48, 2);
    }

    std::pair<juce::String, juce::Colour> statusTag() const
    {
        switch (eng.status)
        {
            case Engine::Status::Downloading: return { "DOWNLOADING", bvr::red };
            case Engine::Status::Converting:  return { "CONVERTING",  bvr::red };
            case Engine::Status::Analyzing:   return { "ANALYZING",   bvr::red };
            case Engine::Status::Ready:       return { "READY",       bvr::textHi };
            case Engine::Status::Error:       return { "ERROR",       bvr::redHot };
            case Engine::Status::Idle:
            default:                          return { "IDLE",        bvr::textLo };
        }
    }

    /** "01 — SOURCE LINK" with a hairline running to the right edge, like the site's section headers. */
    static void sectionLabel(juce::Graphics& g, const juce::String& num, const juce::String& title, int y, int lineEnd = W - M)
    {
        const auto f = bvr::label(10.f, 0.14f);
        g.setFont(f);
        g.setColour(bvr::red);
        g.drawText(num, M, y, 24, 16, juce::Justification::centredLeft);
        const juce::String t = juce::String(juce::CharPointer_UTF8("\xe2\x80\x94  ")) + title;
        g.setColour(bvr::textMid);
        g.drawText(t, M + 22, y, 300, 16, juce::Justification::centredLeft);
        const int tx = M + 22 + juce::GlyphArrangement::getStringWidthInt(f, t) + 12;
        g.setColour(bvr::line);
        g.fillRect(tx, y + 8, lineEnd - tx, 1);
    }

    static void card(juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour(bvr::panel);
        g.fillRoundedRectangle(r.toFloat(), 3.f);
        g.setColour(bvr::line);
        g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 3.f, 1.f);
    }

    static void cardCaption(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& t)
    {
        bvr::drawDiamond(g, { (float) r.getX() + 20.f, (float) r.getY() + 20.f }, 3.5f, bvr::red);
        g.setColour(bvr::textLo);
        g.setFont(bvr::label(10.f, 0.16f));
        g.drawText(t, r.getX() + 30, r.getY() + 12, 100, 16, juce::Justification::centredLeft);
    }

    static void confidenceMeter(juce::Graphics& g, juce::Rectangle<int> r, bool has, float conf)
    {
        const int y = r.getBottom() - 24;
        auto bar = juce::Rectangle<float>((float) r.getX() + 16.f, (float) y + 5.f, (float) r.getWidth() - 90.f, 3.f);
        g.setColour(bvr::line);
        g.fillRect(bar);
        if (has)
        {
            g.setColour(bvr::red);
            g.fillRect(bar.withWidth(bar.getWidth() * juce::jlimit(0.f, 1.f, conf)));
        }
        g.setColour(has ? bvr::textMid : bvr::textLo);
        g.setFont(bvr::label(9.5f, 0.08f));
        g.drawText(has ? "CONF " + juce::String((int) std::round(conf * 100.f)) + "%" : "CONF --",
                   r.getRight() - 72, y - 2, 56, 16, juce::Justification::centredRight);
    }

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
