#pragma once

#include "Common.h"
#include "Widgets.h"

class ArrangeView;

//==============================================================================
/** Eine Audio-Region im Arrange – mit Wellenform, Fades, Takes. */
class ClipComponent : public juce::Component
{
public:
    ClipComponent (ArrangeView&, te::Clip::Ptr);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void updateThumbnail();
    te::Clip::Ptr clip;

private:
    enum class DragMode { none, move, trimStart, trimEnd, fadeIn, fadeOut };

    ArrangeView& arrange;
    std::unique_ptr<te::SmartThumbnail> thumbnail;
    juce::File thumbnailFile;

    DragMode dragMode = DragMode::none;
    te::ClipPosition dragStartPos;
    te::TimeDuration dragStartFadeIn, dragStartFadeOut;
    bool dragDidChange = false;

    DragMode getModeFor (juce::Point<int>) const;
    void showMenu();
    int countOverlappingTakes() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClipComponent)
};

//==============================================================================
/** Zeigt die gerade laufende Aufnahme live an. */
class RecordingClipComponent : public juce::Component, private juce::Timer
{
public:
    RecordingClipComponent (ArrangeView&, te::AudioTrack&);
    void paint (juce::Graphics&) override;

private:
    ArrangeView& arrange;
    te::AudioTrack& track;
    te::RecordingThumbnailManager::Thumbnail::Ptr thumbnail;
    te::TimePosition punchInTime;

    void timerCallback() override;
};

//==============================================================================
class TrackHeader : public juce::Component, private juce::Timer
{
public:
    TrackHeader (ArrangeView&, te::AudioTrack&, int index);
    ~TrackHeader() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

    te::AudioTrack& track;

private:
    ArrangeView& arrange;
    int index;
    juce::Label name;
    PillButton armButton  { "R", std::nullopt, Theme::rec, PillButton::Style::round },
               monButton  { {}, Icons::Type::headphones, Theme::monitor, PillButton::Style::round },
               muteButton { "M", std::nullopt, Theme::mute, PillButton::Style::round },
               soloButton { "S", std::nullopt, Theme::solo, PillButton::Style::round },
               inputButton { "Eingang", Icons::Type::mic, Theme::accent, PillButton::Style::flat };
    float inputLevel = 0.0f;
    te::LevelMeasurer::Client meterClient;
    te::Plugin::Ptr meterPlugin;
    bool meterClientAdded = false;

    void timerCallback() override;
    void showInputMenu();
    void showTrackMenu();
};

//==============================================================================
class TrackLane : public juce::Component
{
public:
    TrackLane (ArrangeView&, te::AudioTrack&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void rebuildClips();
    void updateRecordingClip();

    te::AudioTrack& track;
    juce::OwnedArray<ClipComponent> clips;

private:
    ArrangeView& arrange;
    std::unique_ptr<RecordingClipComponent> recordingClip;
};

//==============================================================================
class TrackRow : public juce::Component
{
public:
    TrackRow (ArrangeView&, te::AudioTrack&, int index);
    void resized() override;

    TrackHeader header;
    TrackLane lane;
};

//==============================================================================
class Ruler : public juce::Component
{
public:
    explicit Ruler (ArrangeView&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    ArrangeView& arrange;
    bool draggingCycle = false;
    te::TimePosition cycleAnchor;
};

//==============================================================================
class PlayheadOverlay : public juce::Component, private juce::Timer
{
public:
    explicit PlayheadOverlay (ArrangeView&);
    void paint (juce::Graphics&) override;

private:
    ArrangeView& arrange;
    float lastX = -1.0f;
    void timerCallback() override;
};

//==============================================================================
/** Hauptansicht: Lineal, Spuren mit Regionen, Playhead, Scrollbars. */
class ArrangeView : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    private juce::ValueTree::Listener,
                    private juce::AsyncUpdater,
                    private juce::ScrollBar::Listener,
                    private juce::ChangeListener
{
public:
    ArrangeView (te::Edit&, ViewState&, te::SelectionManager&);
    ~ArrangeView() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    void zoom (double factor, float anchorX);
    void scrollBy (double seconds);
    void ensurePlayheadVisible();
    void viewChanged();
    void rebuild();

    int getHeaderWidth() const noexcept      { return 230; }
    int getLaneAreaX() const noexcept        { return getHeaderWidth(); }
    int getLaneAreaWidth() const noexcept    { return juce::jmax (1, getWidth() - getHeaderWidth()); }

    te::AudioTrack* getSelectedTrack() const;
    void selectTrack (te::AudioTrack*);

    te::Edit& edit;
    ViewState& view;
    te::SelectionManager& selection;

    /** Wird aufgerufen, wenn Audiodateien auf eine Spur gezogen werden. */
    std::function<void (const juce::File&, te::AudioTrack*, te::TimePosition)> onImportFile;
    std::function<void()> onAddTrack;
    std::function<void()> onImportRequested;
    std::function<void (te::AudioTrack&)> onDeleteTrack;

private:
    Ruler ruler { *this };
    juce::Viewport viewport;
    juce::Component rowsHolder;
    juce::OwnedArray<TrackRow> rows;
    PlayheadOverlay playhead { *this };
    juce::ScrollBar hScroll { false };
    PillButton addTrackButton { "Spur", Icons::Type::plus, Theme::accent, PillButton::Style::flat };
    PillButton emptyImportButton { "Beat laden", Icons::Type::waveform, Theme::accent, PillButton::Style::primary };
    juce::Rectangle<int> dropHighlight;

    void layoutRows();
    void paintEmptyState (juce::Graphics&, juce::Rectangle<int>);
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override       { triggerAsyncUpdate(); needsRebuild = true; }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { triggerAsyncUpdate(); needsRebuild = true; }
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override       { triggerAsyncUpdate(); needsRebuild = true; }
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void handleAsyncUpdate() override;
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    te::Track::Ptr selectedTrackFallback;
    bool needsRebuild = false;
    bool updatingScrollbar = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArrangeView)
};
