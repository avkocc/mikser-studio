#pragma once

#include "Common.h"

//==============================================================================
/** Knopf mit Icon und optionalem Text – für Toolbar, Spurköpfe usw. */
class PillButton : public juce::Button
{
public:
    enum class Style { flat, toolbar, primary, round };

    PillButton (const juce::String& label, std::optional<Icons::Type> icon, juce::Colour onColour, Style s = Style::toolbar)
        : juce::Button (label), iconType (icon), onCol (onColour), style (s)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void setIcon (Icons::Type t)            { iconType = t; repaint(); }
    void setLabel (const juce::String& s)   { setButtonText (s); repaint(); }
    void setOnColour (juce::Colour c)       { onCol = c; repaint(); }
    void setGlowWhenOn (bool b)             { glowWhenOn = b; }
    void setIconColourWhenOff (juce::Colour c) { offIconColour = c; }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        const float radius = style == Style::round ? r.getHeight() * 0.5f : juce::jmin (9.0f, r.getHeight() * 0.32f);

        juce::Colour base;
        juce::Colour fg;

        switch (style)
        {
            case Style::primary:
                base = Theme::accent2;
                fg = juce::Colours::white;
                break;
            case Style::flat:
                base = on ? onCol.withAlpha (0.18f) : juce::Colours::transparentBlack;
                fg = on ? onCol : Theme::textDim;
                break;
            case Style::round:
                base = on ? onCol : Theme::panel3;
                fg = on ? (onCol.getPerceivedBrightness() > 0.6f ? juce::Colours::black : juce::Colours::white) : Theme::textDim;
                break;
            case Style::toolbar:
            default:
                base = on ? onCol.withAlpha (0.20f).overlaidWith (Theme::panel3.withAlpha (0.3f)) : Theme::panel3;
                fg = on ? onCol.brighter (0.2f) : Theme::text.withAlpha (0.88f);
                break;
        }

        if (! isEnabled())   { base = base.withMultipliedAlpha (0.5f); fg = fg.withMultipliedAlpha (0.4f); }
        if (over)            base = base.isTransparent() ? juce::Colours::white.withAlpha (0.05f) : base.brighter (0.07f);
        if (down)            base = base.darker (0.12f);

        if (on && glowWhenOn)
            Theme::glow (g, r, onCol, radius, 0.45f);

        if (style == Style::primary)
        {
            juce::ColourGradient grad (Theme::accent.withAlpha (0.95f), r.getX(), r.getY(), Theme::accent2, r.getRight(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, radius);
            g.setColour (juce::Colours::white.withAlpha (over ? 0.12f : 0.0f));
            g.fillRoundedRectangle (r, radius);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        }
        else if (! base.isTransparent())
        {
            Theme::drawPanel (g, r, radius, base);

            if (on && style == Style::toolbar)
            {
                g.setColour (onCol.withAlpha (0.55f));
                g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
            }
        }

        auto content = r.reduced (style == Style::round ? 2.0f : 8.0f, 2.0f);
        auto text = getButtonText();
        const float iconSize = juce::jmin (content.getHeight(), style == Style::round ? r.getHeight() * 0.62f : 18.0f);

        if (! on && offIconColour)
            fg = isEnabled() ? *offIconColour : offIconColour->withMultipliedAlpha (0.4f);

        if (text.isEmpty() && iconType)
        {
            Icons::draw (g, *iconType, juce::Rectangle<float> (iconSize, iconSize).withCentre (r.getCentre()), fg);
            return;
        }

        auto f = Theme::font (style == Style::round ? r.getHeight() * 0.5f : 12.5f, Theme::Weight::semibold);
        auto textW = juce::GlyphArrangement::getStringWidth (f, text);
        auto totalW = textW + (iconType ? iconSize + 6.0f : 0.0f);
        auto start = content.withSizeKeepingCentre (juce::jmin (totalW, content.getWidth()), content.getHeight());

        if (iconType)
        {
            Icons::draw (g, *iconType, start.removeFromLeft (iconSize).withSizeKeepingCentre (iconSize, iconSize), fg, 1.7f);
            start.removeFromLeft (6.0f);
        }

        g.setColour (fg);
        g.setFont (f);
        g.drawText (text, start, juce::Justification::centredLeft, false);
    }

private:
    std::optional<Icons::Type> iconType;
    juce::Colour onCol;
    Style style;
    bool glowWhenOn = false;
    std::optional<juce::Colour> offIconColour;
};

//==============================================================================
/** Logo + Projektname oben links (Klick öffnet das Projektmenü). */
class ProjectBadge : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick;
    juce::String projectName { "Mikser Studio" };
    bool unsaved = false;

    void setProject (const juce::String& name, bool isUnsaved)
    {
        if (name != projectName || isUnsaved != unsaved)
        {
            projectName = name;
            unsaved = isUnsaved;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();

        if (isMouseOver())
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (r, 9.0f);
        }

        // Logo
        auto logo = r.removeFromLeft (r.getHeight()).reduced (4.0f);
        juce::ColourGradient grad (Theme::accent, logo.getX(), logo.getY(), Theme::accent2, logo.getRight(), logo.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (logo, 9.0f);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawRoundedRectangle (logo.reduced (0.5f), 9.0f, 1.0f);

        const float hs[] = { 6.f, 12.f, 18.f, 10.f, 6.f };
        auto bw = logo.getWidth() / 9.0f;
        g.setColour (juce::Colours::white);
        for (int i = 0; i < 5; ++i)
        {
            auto h = hs[i] * logo.getHeight() / 32.0f;
            g.fillRoundedRectangle (logo.getX() + bw * (1.6f + (float) i * 1.5f), logo.getCentreY() - h / 2, bw * 0.85f, h, bw * 0.4f);
        }

        r.removeFromLeft (10.0f);
        Theme::drawCaps (g, "Mikser Studio", r.removeFromTop (r.getHeight() * 0.48f).toNearestInt(), juce::Justification::bottomLeft, 9.5f, Theme::textDim);

        g.setFont (Theme::font (14.5f, Theme::Weight::semibold));
        g.setColour (Theme::text);
        auto nameArea = r.toNearestInt().withTrimmedTop (1);
        auto label = projectName + (unsaved ? juce::String::fromUTF8 ("  •") : juce::String());
        g.drawText (label, nameArea.withTrimmedRight (16), juce::Justification::topLeft, true);

        auto w = juce::jmin ((float) nameArea.getWidth() - 14.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label));
        Icons::draw (g, Icons::Type::chevronDown, juce::Rectangle<float> ((float) nameArea.getX() + w + 4.0f, (float) nameArea.getY() + 1.0f, 13.0f, 13.0f),
                     Theme::textDim, 1.6f);
    }

    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override   { if (e.mouseWasClicked() && onClick) onClick(); }
};
