#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

/** bvrco brand palette: black + red (matches bvrco.netlify.app, theme colour #09090c). */
namespace bvr
{
    const juce::Colour bg       (0xff09090c);   // site background
    const juce::Colour panel    (0xff111115);   // cards
    const juce::Colour panelHi  (0xff18181d);   // hover / raised
    const juce::Colour line     (0xff24242b);   // hairlines, outlines
    const juce::Colour red      (0xffe5132b);   // primary accent
    const juce::Colour redHot   (0xffff3346);   // hover / highlights
    const juce::Colour redDeep  (0xff5c0711);   // dark red fills
    const juce::Colour textHi   (0xfff3f1ee);   // primary text (warm white)
    const juce::Colour textMid  (0xffa9a7ad);
    const juce::Colour textLo   (0xff67666d);   // captions, labels

    /** Embedded typefaces so the plugin looks the same on every machine. */
    struct Fonts
    {
        juce::Typeface::Ptr display, displayMed, mono, monoMed;

        Fonts()
        {
            display    = juce::Typeface::createSystemTypefaceFor(BinaryData::SpaceGroteskBold_ttf,    BinaryData::SpaceGroteskBold_ttfSize);
            displayMed = juce::Typeface::createSystemTypefaceFor(BinaryData::SpaceGroteskMedium_ttf,  BinaryData::SpaceGroteskMedium_ttfSize);
            mono       = juce::Typeface::createSystemTypefaceFor(BinaryData::JetBrainsMonoBold_ttf,   BinaryData::JetBrainsMonoBold_ttfSize);
            monoMed    = juce::Typeface::createSystemTypefaceFor(BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize);
        }
    };

    inline juce::Font make(const juce::Typeface::Ptr& t, float h, float kerning = 0.f)
    {
        return juce::Font(juce::FontOptions(t).withHeight(h).withKerningFactor(kerning));
    }

    // Big headings / numbers (Space Grotesk Bold)
    inline juce::Font display(float h, float k = -0.02f) { juce::SharedResourcePointer<Fonts> f; return make(f->display, h, k); }
    // Body text (Space Grotesk Medium)
    inline juce::Font body(float h)                      { juce::SharedResourcePointer<Fonts> f; return make(f->displayMed, h); }
    // Uppercase technical labels, like "01 — HERRAMIENTAS DE AUDIO" on the site
    inline juce::Font label(float h, float k = 0.12f)    { juce::SharedResourcePointer<Fonts> f; return make(f->mono, h, k); }
    inline juce::Font mono(float h)                      { juce::SharedResourcePointer<Fonts> f; return make(f->monoMed, h); }

    /** The ◆ diamond from the bvrco logo. */
    inline void drawDiamond(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
    {
        juce::Path p;
        p.startNewSubPath(c.x, c.y - r);
        p.lineTo(c.x + r, c.y);
        p.lineTo(c.x, c.y + r);
        p.lineTo(c.x - r, c.y);
        p.closeSubPath();
        g.setColour(col);
        g.fillPath(p);
    }
}

class BvrcoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BvrcoLookAndFeel()
    {
        using namespace bvr;
        setColour(juce::ResizableWindow::backgroundColourId, bg);

        setColour(juce::TextButton::buttonColourId, panel);
        setColour(juce::TextButton::buttonOnColourId, red);
        setColour(juce::TextButton::textColourOffId, textHi);
        setColour(juce::TextButton::textColourOnId, textHi);

        setColour(juce::TextEditor::backgroundColourId, panel);
        setColour(juce::TextEditor::textColourId, textHi);
        setColour(juce::TextEditor::highlightColourId, red.withAlpha(0.35f));
        setColour(juce::TextEditor::highlightedTextColourId, textHi);
        setColour(juce::TextEditor::outlineColourId, line);
        setColour(juce::TextEditor::focusedOutlineColourId, red);
        setColour(juce::CaretComponent::caretColourId, red);

        setColour(juce::ComboBox::backgroundColourId, panel);
        setColour(juce::ComboBox::textColourId, textHi);
        setColour(juce::ComboBox::outlineColourId, line);
        setColour(juce::ComboBox::arrowColourId, red);
        setColour(juce::ComboBox::focusedOutlineColourId, red);

        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, textMid);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, redDeep);
        setColour(juce::PopupMenu::highlightedTextColourId, textHi);
    }

    // ---- Buttons: flat, square-ish, uppercase mono text ----
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& base,
                              bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        const bool primary = (bool) b.getProperties()["primary"];
        auto fill = base;
        if (! b.isEnabled())   fill = primary ? bvr::redDeep : bvr::panel;
        else if (down)         fill = primary ? bvr::red.darker(0.25f) : bvr::bg;
        else if (over)         fill = primary ? bvr::redHot : bvr::panelHi;

        g.setColour(fill);
        g.fillRoundedRectangle(r, 3.f);

        if (! primary)
        {
            g.setColour(over && b.isEnabled() ? bvr::red : bvr::line);
            g.drawRoundedRectangle(r, 3.f, 1.f);
        }
    }

    juce::Font getTextButtonFont(juce::TextButton&, int h) override
    {
        return bvr::label(juce::jmin(12.5f, (float) h * 0.42f));
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont(getTextButtonFont(b, b.getHeight()));
        g.setColour(b.findColour(juce::TextButton::textColourOffId).withMultipliedAlpha(b.isEnabled() ? 1.f : 0.4f));
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
    }

    // ---- Text editor ----
    void fillTextEditorBackground(juce::Graphics& g, int w, int h, juce::TextEditor& e) override
    {
        g.setColour(e.findColour(juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle(0.f, 0.f, (float) w, (float) h, 3.f);
    }

    void drawTextEditorOutline(juce::Graphics& g, int w, int h, juce::TextEditor& e) override
    {
        const bool focus = e.hasKeyboardFocus(true) && ! e.isReadOnly();
        g.setColour(focus ? bvr::red : bvr::line);
        g.drawRoundedRectangle(0.5f, 0.5f, (float) w - 1.f, (float) h - 1.f, 3.f, focus ? 1.5f : 1.f);
    }

    // ---- Combo box ----
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float>(0.f, 0.f, (float) w, (float) h).reduced(0.5f);
        const bool over = box.isMouseOver(true);
        g.setColour(over ? bvr::panelHi : bvr::panel);
        g.fillRoundedRectangle(r, 3.f);
        g.setColour(box.hasKeyboardFocus(true) || over ? bvr::red : bvr::line);
        g.drawRoundedRectangle(r, 3.f, 1.f);

        // chevron
        const float cx = (float) w - 16.f, cy = (float) h * 0.5f;
        juce::Path p;
        p.startNewSubPath(cx - 4.f, cy - 2.f);
        p.lineTo(cx, cy + 2.5f);
        p.lineTo(cx + 4.f, cy - 2.f);
        g.setColour(bvr::red);
        g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override { return bvr::mono(12.f); }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& l) override
    {
        l.setBounds(4, 1, box.getWidth() - 30, box.getHeight() - 2);
        l.setFont(getComboBoxFont(box));
    }

    // ---- Popup menu ----
    juce::Font getPopupMenuFont() override { return bvr::mono(13.f); }

    void drawPopupMenuBackground(juce::Graphics& g, int w, int h) override
    {
        g.fillAll(bvr::panel);
        g.setColour(bvr::line);
        g.drawRect(0, 0, w, h, 1);
    }

    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                           bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                           const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* textCol) override
    {
        if (isSeparator || hasSubMenu || icon != nullptr || shortcut.isNotEmpty() || textCol != nullptr)
        {
            LookAndFeel_V4::drawPopupMenuItem(g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu,
                                              text, shortcut, icon, textCol);
            return;
        }

        auto r = area.reduced(1, 0);
        if (isHighlighted && isActive)
        {
            g.setColour(bvr::redDeep);
            g.fillRect(r);
        }
        if (isTicked)
            bvr::drawDiamond(g, { (float) r.getX() + 14.f, (float) r.getCentreY() }, 4.f, bvr::red);

        g.setColour(isHighlighted || isTicked ? bvr::textHi : bvr::textMid);
        g.setFont(getPopupMenuFont());
        g.drawText(text, r.withTrimmedLeft(28), juce::Justification::centredLeft, true);
    }
};
