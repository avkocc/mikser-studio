#pragma once

#include <JuceHeader.h>

namespace te = tracktion;
using namespace std::literals;

//==============================================================================
// Farben & Maße – dunkles Studio-Design im Mikser-Stil
namespace Theme
{
    inline const juce::Colour bg        { 0xff111215 };
    inline const juce::Colour panel     { 0xff18191d };
    inline const juce::Colour panel2    { 0xff1f2126 };
    inline const juce::Colour panel3    { 0xff272a31 };
    inline const juce::Colour line      { 0xff2e313a };
    inline const juce::Colour text      { 0xffe7e9ee };
    inline const juce::Colour textDim   { 0xff8b909c };
    inline const juce::Colour accent    { 0xff8e9bff };   // Mikser-Violettblau
    inline const juce::Colour accent2   { 0xff5d4ff2 };
    inline const juce::Colour rec       { 0xffff4d4f };
    inline const juce::Colour play      { 0xff3ddc84 };
    inline const juce::Colour mute      { 0xffffb020 };
    inline const juce::Colour solo      { 0xfff5d90a };
    inline const juce::Colour monitor   { 0xff3ec6ff };

    inline juce::Colour trackColour (int index)
    {
        static const juce::uint32 cols[] = { 0xff8e9bff, 0xffff7a59, 0xff3ddc84, 0xfff7c948,
                                             0xff3ec6ff, 0xffd47cff, 0xffff5c8a, 0xff58e1c1 };
        return juce::Colour (cols[(size_t) index % std::size (cols)]);
    }

    inline juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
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
