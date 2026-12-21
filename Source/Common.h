#pragma once

#include <JuceHeader.h>
#include <BinaryData.h>

namespace te = tracktion;
using namespace std::literals;

//==============================================================================
// Farben & Maße – dunkles Studio-Design im Mikser-Stil (Logic-artig)
namespace Theme
{
    inline const juce::Colour bg        { 0xff1a1b1e };   // Grafit wie Logic
    inline const juce::Colour panel     { 0xff222327 };
    inline const juce::Colour panel2    { 0xff292a2f };
    inline const juce::Colour panel3    { 0xff33353b };
    inline const juce::Colour lane      { 0xff1f2024 };
    inline const juce::Colour laneAlt   { 0xff232429 };
    inline const juce::Colour line      { 0xff383a41 };
    inline const juce::Colour lineSoft  { 0xff2c2e34 };
    inline const juce::Colour text      { 0xffeceef2 };
    inline const juce::Colour textDim   { 0xff9a9ea8 };
    inline const juce::Colour textFaint { 0xff6b6f79 };
    inline const juce::Colour raised    { 0xff3d3f46 };
    inline const juce::Colour lcd       { 0xff0d1015 };
    inline const juce::Colour accent    { 0xff9aa5ff };   // Mikser-Violettblau
    inline const juce::Colour accent2   { 0xff6a5cff };
    inline const juce::Colour rec       { 0xffff4d57 };
    inline const juce::Colour play      { 0xff3ddc84 };
    inline const juce::Colour mute      { 0xffffa53d };
    inline const juce::Colour solo      { 0xfff5d90a };
    inline const juce::Colour monitor   { 0xff45c8ff };
    inline const juce::Colour cycle     { 0xfff7c948 };

    inline juce::Colour trackColour (int index)
    {
        static const juce::uint32 cols[] = { 0xff8e9bff, 0xffff7a59, 0xff3ddc84, 0xfff7c948,
                                             0xff45c8ff, 0xffd47cff, 0xffff5c8a, 0xff58e1c1 };
        return juce::Colour (cols[(size_t) index % std::size (cols)]);
    }

    enum class Weight { regular, semibold, bold };

    inline juce::Typeface::Ptr typeface (Weight w)
    {
        static auto regular  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf,  BinaryData::InterRegular_otfSize);
        static auto semibold = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
        static auto bold     = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf,     BinaryData::InterBold_otfSize);
        return w == Weight::bold ? bold : (w == Weight::semibold ? semibold : regular);
    }

    inline juce::Typeface::Ptr monoTypeface()
    {
        static auto mono = juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoSemiBold_ttf, BinaryData::JetBrainsMonoSemiBold_ttfSize);
        return mono;
    }

    inline juce::Font font (float h, Weight w = Weight::regular)
    {
        return juce::Font (juce::FontOptions (typeface (w)).withHeight (h));
    }

    inline juce::Font font (float h, bool bold)   { return font (h, bold ? Weight::semibold : Weight::regular); }

    inline juce::Font mono (float h)
    {
        return juce::Font (juce::FontOptions (monoTypeface()).withHeight (h));
    }

    /** Kleine Großbuchstaben-Beschriftung mit Sperrung */
    inline void drawCaps (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
                          juce::Justification j, float h = 9.5f, juce::Colour c = textDim)
    {
        auto f = font (h, Weight::semibold).withExtraKerningFactor (0.12f);
        g.setFont (f);
        g.setColour (c);
        g.drawText (text.toUpperCase(), r, j, false);
    }

    /** Erhabene Fläche mit feinem Glanz oben */
    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour base, bool inset = false)
    {
        if (inset)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (r, radius);
            g.setColour (base);
            g.fillRoundedRectangle (r.reduced (0.5f).withTrimmedTop (1.0f), radius);
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
            return;
        }

        juce::ColourGradient grad (base.brighter (0.05f), 0, r.getY(), base.darker (0.08f), 0, r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    inline void glow (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radius, float amount = 0.35f)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (c.withAlpha (amount / (float) (i * 2)));
            g.fillRoundedRectangle (r.expanded ((float) i * 2.0f), radius + (float) i * 2.0f);
        }
    }
}

//==============================================================================
// Vektor-Icons (alle in einem 24x24-Raster gezeichnet)
namespace Icons
{
    enum class Type { toStart, play, stop, record, cycle, metronome, countIn, magnet, bolt, mixer, exportFile,
                      mic, headphones, plus, folder, waveform, power, chevronDown, music, inspector, clock };

    inline void draw (juce::Graphics& g, Type type, juce::Rectangle<float> area, juce::Colour c, float stroke = 1.8f)
    {
        auto s = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
        auto t = juce::AffineTransform::scale (s).translated (area.getCentreX() - 12.0f * s, area.getCentreY() - 12.0f * s);
        juce::PathStrokeType st (stroke / s * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (c);

        juce::Path p;
        auto strokeIt = [&] { g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t); };
        auto fillIt   = [&] { g.fillPath (p, t); };

        switch (type)
        {
            case Type::play:
                p.startNewSubPath (8, 5.5f); p.lineTo (19, 12); p.lineTo (8, 18.5f); p.closeSubPath();
                p = p.createPathWithRoundedCorners (1.5f); fillIt(); break;
            case Type::stop:
                p.addRoundedRectangle (6.5f, 6.5f, 11, 11, 2.0f); fillIt(); break;
            case Type::record:
                p.addEllipse (6, 6, 12, 12); fillIt(); break;
            case Type::toStart:
                p.addRoundedRectangle (5.5f, 6, 2.2f, 12, 1.0f); fillIt(); p.clear();
                p.startNewSubPath (18.5f, 6); p.lineTo (9, 12); p.lineTo (18.5f, 18); p.closeSubPath();
                p = p.createPathWithRoundedCorners (1.3f); fillIt(); break;
            case Type::cycle:
                p.addCentredArc (12, 12, 7, 5.5f, 0, 0.5f, juce::MathConstants<float>::twoPi - 0.6f, true); strokeIt(); p.clear();
                p.startNewSubPath (13.5f, 4.0f); p.lineTo (17.5f, 6.6f); p.lineTo (13.3f, 8.8f); strokeIt(); break;
            case Type::metronome:
                p.startNewSubPath (9, 4); p.lineTo (15, 4); p.lineTo (19, 20); p.lineTo (5, 20); p.closeSubPath(); strokeIt(); p.clear();
                p.startNewSubPath (12, 16); p.lineTo (17, 7); strokeIt(); break;
            case Type::countIn:
                p.addEllipse (4.5f, 4.5f, 15, 15); strokeIt(); p.clear();
                p.startNewSubPath (10.5f, 9); p.lineTo (12.5f, 7.5f); p.lineTo (12.5f, 16.5f); strokeIt(); break;
            case Type::magnet:
                p.startNewSubPath (6, 5); p.lineTo (6, 12); p.cubicTo (6, 20, 18, 20, 18, 12); p.lineTo (18, 5); strokeIt(); p.clear();
                p.startNewSubPath (10, 5); p.lineTo (10, 12); p.cubicTo (10, 15, 14, 15, 14, 12); p.lineTo (14, 5); strokeIt(); break;
            case Type::bolt:
                p.startNewSubPath (13.5f, 3); p.lineTo (6, 13.5f); p.lineTo (11.5f, 13.5f); p.lineTo (10.5f, 21);
                p.lineTo (18, 10.5f); p.lineTo (12.5f, 10.5f); p.closeSubPath(); p = p.createPathWithRoundedCorners (1.0f); fillIt(); break;
            case Type::mixer:
                for (float x : { 6.0f, 12.0f, 18.0f }) { p.startNewSubPath (x, 4); p.lineTo (x, 20); }
                strokeIt(); p.clear();
                p.addRoundedRectangle (4, 13, 4, 3, 1); p.addRoundedRectangle (10, 7, 4, 3, 1); p.addRoundedRectangle (16, 11, 4, 3, 1); fillIt(); break;
            case Type::exportFile:
                p.startNewSubPath (12, 15); p.lineTo (12, 4); p.startNewSubPath (8, 8); p.lineTo (12, 4); p.lineTo (16, 8);
                p.startNewSubPath (5, 13); p.lineTo (5, 19); p.lineTo (19, 19); p.lineTo (19, 13); strokeIt(); break;
            case Type::mic:
                p.addRoundedRectangle (9, 3.5f, 6, 11, 3); strokeIt(); p.clear();
                p.startNewSubPath (6, 11.5f); p.cubicTo (6, 19, 18, 19, 18, 11.5f); p.startNewSubPath (12, 17.5f); p.lineTo (12, 21); strokeIt(); break;
            case Type::headphones:
                p.startNewSubPath (5, 16); p.lineTo (5, 12); p.cubicTo (5, 3, 19, 3, 19, 12); p.lineTo (19, 16); strokeIt(); p.clear();
                p.addRoundedRectangle (3.5f, 13, 4, 7, 1.5f); p.addRoundedRectangle (16.5f, 13, 4, 7, 1.5f); fillIt(); break;
            case Type::plus:
                p.startNewSubPath (12, 5); p.lineTo (12, 19); p.startNewSubPath (5, 12); p.lineTo (19, 12); strokeIt(); break;
            case Type::folder:
                p.startNewSubPath (3.5f, 7); p.lineTo (3.5f, 18.5f); p.lineTo (20.5f, 18.5f); p.lineTo (20.5f, 8.5f);
                p.lineTo (11.5f, 8.5f); p.lineTo (9.5f, 5.5f); p.lineTo (3.5f, 5.5f); p.closeSubPath();
                p = p.createPathWithRoundedCorners (1.5f); strokeIt(); break;
            case Type::waveform:
            {
                const float hs[] = { 3, 7, 12, 6, 15, 9, 4 };
                for (int i = 0; i < 7; ++i) { auto x = 3.0f + (float) i * 3.0f; p.startNewSubPath (x, 12 - hs[i] / 2); p.lineTo (x, 12 + hs[i] / 2); }
                strokeIt(); break;
            }
            case Type::power:
                p.addCentredArc (12, 13, 7, 7, 0, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
                p.startNewSubPath (12, 4); p.lineTo (12, 12); strokeIt(); break;
            case Type::chevronDown:
                p.startNewSubPath (7, 10); p.lineTo (12, 15); p.lineTo (17, 10); strokeIt(); break;
            case Type::music:
                p.startNewSubPath (9, 17); p.lineTo (9, 5.5f); p.lineTo (19, 3.5f); p.lineTo (19, 15); strokeIt(); p.clear();
                p.addEllipse (4.5f, 14.5f, 5, 4.5f); p.addEllipse (14.5f, 12.5f, 5, 4.5f); fillIt(); break;
            case Type::inspector:
                p.addRoundedRectangle (3.5f, 5, 17, 14, 2.5f); strokeIt(); p.clear();
                p.startNewSubPath (9.5f, 5); p.lineTo (9.5f, 19); strokeIt(); break;
            case Type::clock:
                p.addEllipse (4, 4, 16, 16); p.startNewSubPath (12, 8); p.lineTo (12, 12); p.lineTo (15, 14); strokeIt(); break;
        }
        juce::ignoreUnused (st);
    }
}

//==============================================================================
// Gemeinsamer Ansichtszustand der Arrange-Ansicht
struct ViewState
{
    double pixelsPerSecond = 40.0;
    double scrollSeconds   = 0.0;
    int    trackHeight     = 96;
    bool   snapToGrid      = true;

    std::function<void()> onChanged;

    float timeToX (te::TimePosition t) const noexcept
    {
        return (float) ((t.inSeconds() - scrollSeconds) * pixelsPerSecond);
    }

    te::TimePosition xToTime (float x) const noexcept
    {
        return te::TimePosition::fromSeconds (juce::jmax (0.0, x / pixelsPerSecond + scrollSeconds));
    }

    void changed()  { if (onChanged) onChanged(); }
};

//==============================================================================
namespace Helpers
{
    inline te::TimePosition snap (te::Edit& edit, te::TimePosition t, bool enabled)
    {
        if (! enabled)
            return t;

        // auf Viertelschläge (1/16 bei 4/4) einrasten
        auto& ts = edit.tempoSequence;
        auto beats = ts.toBeats (t).inBeats();
        auto snapped = std::round (beats * 4.0) / 4.0;
        return ts.toTime (te::BeatPosition::fromBeats (juce::jmax (0.0, snapped)));
    }

    inline juce::String formatTime (double seconds)
    {
        auto ms = juce::roundToInt (seconds * 1000.0);
        return juce::String::formatted ("%d:%02d.%d", ms / 60000, (ms / 1000) % 60, (ms % 1000) / 100);
    }

    inline juce::String formatBarsBeats (te::Edit& edit, te::TimePosition t)
    {
        auto bb = edit.tempoSequence.toBarsAndBeats (t);
        return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1) + "."
             + juce::String ((int) (bb.getFractionalBeats().inBeats() * 4.0) + 1);
    }

    inline te::TimePosition getEndOfContent (te::Edit& edit)
    {
        te::TimePosition end;

        for (auto t : te::getAudioTracks (edit))
            for (auto c : t->getClips())
                end = juce::jmax (end, c->getPosition().getEnd());

        return end;
    }

    /** Alle Effekt-Plugins einer Spur (ohne Lautstärke/Meter). */
    inline juce::Array<te::Plugin*> getInsertPlugins (te::PluginList& list, te::AudioTrack* track)
    {
        juce::Array<te::Plugin*> result;

        for (auto p : list.getPlugins())
        {
            if (track != nullptr && (p == track->getVolumePlugin() || p == track->getLevelMeterPlugin()))
                continue;

            if (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (p) != nullptr)
                continue;

            result.add (p);
        }

        return result;
    }

    /** Versucht eine BPM-Zahl aus einem Dateinamen wie "Beat_140bpm.wav" zu lesen. */
    inline double bpmFromFileName (const juce::String& name)
    {
        auto lower = name.toLowerCase();
        auto idx = lower.indexOf ("bpm");

        if (idx > 0)
        {
            int start = idx;
            while (start > 0 && (juce::CharacterFunctions::isDigit (lower[start - 1]) || lower[start - 1] == ' ' || lower[start - 1] == '.'))
                --start;

            auto v = lower.substring (start, idx).trim().getDoubleValue();
            if (v >= 50.0 && v <= 220.0)
                return v;
        }

        // auch "_140_" o.ä. am Wortende erkennen
        juce::StringArray tokens;
        tokens.addTokens (lower, " _-()[]", {});

        for (auto& tok : tokens)
            if (tok.containsOnly ("0123456789"))
                if (auto v = tok.getIntValue(); v >= 60 && v <= 200)
                    return v;

        return 0.0;
    }
}
