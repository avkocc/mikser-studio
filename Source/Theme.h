#pragma once

#include "Common.h"

//==============================================================================
class StudioLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StudioLookAndFeel()
    {
        auto scheme = juce::LookAndFeel_V4::getDarkColourScheme();
        scheme.setUIColour (ColourScheme::windowBackground, Theme::bg);
        scheme.setUIColour (ColourScheme::widgetBackground, Theme::panel2);
        scheme.setUIColour (ColourScheme::menuBackground, Theme::panel2);
        scheme.setUIColour (ColourScheme::outline, Theme::line);
        scheme.setUIColour (ColourScheme::defaultText, Theme::text);
        scheme.setUIColour (ColourScheme::defaultFill, Theme::accent);
        scheme.setUIColour (ColourScheme::highlightedText, juce::Colours::white);
        scheme.setUIColour (ColourScheme::highlightedFill, Theme::accent2);
        scheme.setUIColour (ColourScheme::menuText, Theme::text);
        setColourScheme (scheme);

        setColour (juce::TextButton::buttonColourId, Theme::panel3);
        setColour (juce::TextButton::buttonOnColourId, Theme::accent2);
        setColour (juce::TextButton::textColourOffId, Theme::text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::ComboBox::backgroundColourId, Theme::panel3);
        setColour (juce::ComboBox::outlineColourId, Theme::line);
        setColour (juce::Label::textColourId, Theme::text);
        setColour (juce::TextEditor::backgroundColourId, Theme::panel3);
        setColour (juce::TextEditor::outlineColourId, Theme::line);
        setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
        setColour (juce::PopupMenu::backgroundColourId, Theme::panel2);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::accent2);
        setColour (juce::ScrollBar::thumbColourId, Theme::panel3.brighter (0.25f));
        setColour (juce::ResizableWindow::backgroundColourId, Theme::bg);
        setColour (juce::DocumentWindow::textColourId, Theme::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, Theme::panel);
        setColour (juce::Slider::textBoxTextColourId, Theme::text);
        setColour (juce::ToggleButton::tickColourId, Theme::accent);
        setColour (juce::ListBox::backgroundColourId, Theme::panel);
        setColour (juce::TableHeaderComponent::backgroundColourId, Theme::panel2);
        setColour (juce::AlertWindow::backgroundColourId, Theme::panel2);
        setColour (juce::AlertWindow::textColourId, Theme::text);
        setColour (juce::AlertWindow::outlineColourId, Theme::line);
    }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultMonospacedFontName())
            return Theme::monoTypeface();

        return Theme::typeface (f.isBold() ? Theme::Weight::semibold : Theme::Weight::regular);
    }

    juce::Font getAlertWindowTitleFont() override       { return Theme::font (17.0f, Theme::Weight::bold); }
    juce::Font getAlertWindowMessageFont() override     { return Theme::font (14.0f); }
    juce::Font getAlertWindowFont() override            { return Theme::font (13.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Theme::font (13.0f); }
    juce::Font getLabelFont (juce::Label& l) override   { return l.getFont().getTypefacePtr() != nullptr ? l.getFont() : Theme::font (13.0f); }

    void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
    {
        auto r = alert.getLocalBounds().toFloat();
        g.setColour (Theme::panel2);
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
        g.setColour (Theme::text);
        layout.draw (g, textArea.toFloat().withTrimmedLeft (4.0f));
    }

    int getAlertWindowButtonHeight() override           { return 32; }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override
    {
        if (isSeparator)
        {
            g.setColour (Theme::line);
            g.fillRect (area.reduced (10, 0).withHeight (1).withY (area.getCentreY()));
            return;
        }

        auto r = area.reduced (5, 1);

        if (isHighlighted && isActive)
        {
            juce::ColourGradient grad (Theme::accent2, (float) r.getX(), 0, Theme::accent2.darker (0.15f), (float) r.getRight(), 0, false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
        }

        auto col = textColour != nullptr ? *textColour : Theme::text;
        if (isHighlighted && isActive) col = juce::Colours::white;
        if (! isActive) col = Theme::textFaint;

        auto content = r.reduced (10, 0);
        auto tickArea = content.removeFromLeft (16);

        if (isTicked)
        {
            juce::Path p;
            p.startNewSubPath ((float) tickArea.getX() + 1.0f, (float) tickArea.getCentreY());
            p.lineTo ((float) tickArea.getX() + 5.0f, (float) tickArea.getCentreY() + 4.0f);
            p.lineTo ((float) tickArea.getX() + 12.0f, (float) tickArea.getCentreY() - 4.0f);
            g.setColour (isHighlighted ? juce::Colours::white : Theme::accent);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        juce::ignoreUnused (icon);
        g.setColour (col);
        g.setFont (getPopupMenuFont());

        if (hasSubMenu)
        {
            auto arrow = content.removeFromRight (12).toFloat();
            juce::Path p;
            p.startNewSubPath (arrow.getX() + 3.0f, arrow.getCentreY() - 4.0f);
            p.lineTo (arrow.getX() + 7.0f, arrow.getCentreY());
            p.lineTo (arrow.getX() + 3.0f, arrow.getCentreY() + 4.0f);
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        if (shortcutKeyText.isNotEmpty())
        {
            g.setColour (col.withAlpha (0.55f));
            g.drawText (shortcutKeyText, content.removeFromRight (70), juce::Justification::centredRight);
            g.setColour (col);
        }

        g.drawFittedText (text, content, juce::Justification::centredLeft, 1);
    }

    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
    {
        Theme::drawCaps (g, name, area.reduced (16, 0).withTrimmedTop (4), juce::Justification::centredLeft, 10.0f, Theme::textDim);
    }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& w, int& h) override
    {
        LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardHeight, w, h);
        if (! isSeparator) h = juce::jmax (h, 26);
        w += 24;
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        auto r = juce::Rectangle<float> ((float) width, (float) height);
        g.setColour (Theme::raised);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (Theme::text);
        g.setFont (Theme::font (12.5f));
        g.drawFittedText (text, r.toNearestInt().reduced (8, 4), juce::Justification::centredLeft, 4);
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        auto w = juce::jmin (320, (int) juce::GlyphArrangement::getStringWidth (Theme::font (12.5f), text) + 20);
        auto lines = (int) std::ceil (juce::GlyphArrangement::getStringWidth (Theme::font (12.5f), text) / 300.0f);
        auto h = 10 + 17 * juce::jmax (1, lines);
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 12) : pos.y + 20, w, h).constrainedWithin (parent);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return Theme::font (juce::jmin (14.0f, (float) buttonHeight * 0.5f), true);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bgColour,
                               bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : bgColour;

        if (! b.isEnabled())   c = c.withMultipliedAlpha (0.4f);
        if (highlighted)       c = c.brighter (0.08f);
        if (down)              c = c.darker (0.15f);

        juce::ColourGradient grad (c.brighter (0.06f), 0, r.getY(), c.darker (0.06f), 0, r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (b.getToggleState() ? 0.18f : 0.06f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    //==============================================================================
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
            return;
        }

        // Kanalzug-Fader wie am Pult
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        auto track = r.withSizeKeepingCentre (4.0f, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (track, 2.0f);

        // 0-dB-Markierung
        auto zeroPos = (float) s.valueToProportionOfLength (te::decibelsToVolumeFaderPosition (0.0f));
        auto zeroY = r.getBottom() - zeroPos * r.getHeight();
        g.setColour (Theme::textDim.withAlpha (0.6f));
        g.drawHorizontalLine ((int) zeroY, r.getX() + 2, r.getRight() - 2);

        auto fill = track.withTop (sliderPos);
        g.setColour (s.findColour (juce::Slider::trackColourId).withAlpha (0.8f));
        g.fillRoundedRectangle (fill, 2.0f);

        auto cap = juce::Rectangle<float> (r.getCentreX() - 13.0f, sliderPos - 9.0f, 26.0f, 18.0f);
        juce::ColourGradient capGrad (juce::Colour (0xffd9dde6), 0, cap.getY(), juce::Colour (0xff8a909c), 0, cap.getBottom(), false);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (cap.translated (0, 2), 3.0f);
        g.setGradientFill (capGrad);
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawHorizontalLine ((int) cap.getCentreY(), cap.getX() + 3, cap.getRight() - 3);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        // Alu-Regler mit Lichtring (wie die Mikser-Plugins)
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        auto size = juce::jmin (r.getWidth(), r.getHeight());
        auto c = r.withSizeKeepingCentre (size, size);
        auto centre = c.getCentre();
        auto radius = size * 0.5f;

        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        auto angle = startAngle + pos * (endAngle - startAngle);
        auto mid = startAngle + 0.5f * (endAngle - startAngle);

        juce::Path ring;
        ring.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0, startAngle, endAngle, true);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.strokePath (ring, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0,
                           bipolar ? mid : startAngle, angle, true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        auto knob = c.reduced (size * 0.2f);
        juce::ColourGradient kg (juce::Colour (0xffe3e6ee), knob.getX(), knob.getY(),
                                 juce::Colour (0xff7d828e), knob.getRight(), knob.getBottom(), false);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (knob.translated (0, 1.5f));
        g.setGradientFill (kg);
        g.fillEllipse (knob);

        juce::Path p;
        auto pr = knob.getWidth() * 0.5f;
        p.addRoundedRectangle (-1.2f, -pr + 2.0f, 2.4f, pr * 0.5f, 1.0f);
        g.setColour (juce::Colour (0xff22242a));
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (centre));
    }

    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        return LookAndFeel_V4::getSliderLayout (s);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (Theme::font (11.0f));
        return l;
    }

    //==============================================================================
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (Theme::panel2);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRect (0, 0, w, h);
    }

    juce::Font getPopupMenuFont() override               { return Theme::font (13.5f); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> ((float) w, (float) h).reduced (0.5f);
        Theme::drawPanel (g, r, 7.0f, Theme::panel3);
        Icons::draw (g, Icons::Type::chevronDown, r.removeFromRight (24.0f).withSizeKeepingCentre (14.0f, 14.0f), Theme::textDim, 1.6f);
    }

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override
    {
        auto thumb = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize)
                              : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
        g.setColour (Theme::panel3.brighter (over || down ? 0.4f : 0.2f));
        g.fillRoundedRectangle (thumb.toFloat().reduced (2.0f), 3.0f);
    }

    void drawDocumentWindowTitleBar (juce::DocumentWindow& w, juce::Graphics& g, int width, int height,
                                     int titleSpaceX, int titleSpaceW, const juce::Image* icon, bool drawTitleTextOnLeft) override
    {
        g.fillAll (Theme::panel);
        LookAndFeel_V4::drawDocumentWindowTitleBar (w, g, width, height, titleSpaceX, titleSpaceW, icon, drawTitleTextOnLeft);
    }
};
