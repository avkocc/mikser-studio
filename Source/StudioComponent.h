#pragma once

#include "Common.h"
#include "Arrange.h"
#include "Mixer.h"
#include "Widgets.h"

//==============================================================================
/** Großes Positions-Display (Takt + Zeit + BPM) in der Mitte der Toolbar. */
class TransportDisplay : public juce::Component, private juce::Timer
{
public:
    explicit TransportDisplay (te::Edit&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void (double)> onBpmChanged;

private:
    te::Edit& edit;
    juce::Label bpmLabel;
    void timerCallback() override   { repaint(); refreshBpm(); }
    std::array<juce::Rectangle<int>, 4> getFieldAreas() const;
    void refreshBpm();
};

//==============================================================================
class StudioComponent : public juce::Component,
                        public juce::MenuBarModel,
                        private juce::Timer,
                        private juce::ChangeListener
{
public:
    explicit StudioComponent (te::Engine&);
    ~StudioComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // Projekt
    void newProject();
    void openProject();
    void openProjectFile (const juce::File&);
    void saveProject();
    void saveProjectAs();
    void exportAudio();
    void showAudioSettings();
    void showPluginScanner();
    bool closeProject();

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
    void menuItemSelected (int, int) override {}

    std::function<void (const juce::String&)> onTitleChanged;

    te::Edit* getEdit() const noexcept      { return edit.get(); }

    /** Automatischer Funktionstest (für CI / Entwicklung): --selftest beat.wav vocal.wav ausgabeordner */
    void runSelfTest (juce::File beat, juce::File vocal, juce::File outDir);

private:
    te::Engine& engine;
    std::unique_ptr<te::Edit> edit;
    te::SelectionManager selection { engine };
    ViewState view;

    std::unique_ptr<ArrangeView> arrange;
    std::unique_ptr<MixerView> mixer;
    std::unique_ptr<InspectorView> inspector;
    std::unique_ptr<juce::Component> welcome;
    std::unique_ptr<TransportDisplay> display;

    ProjectBadge projectButton;
    PillButton importButton   { juce::String::fromUTF8 ("Beat laden"), Icons::Type::waveform, Theme::accent };
    PillButton toStartButton  { {}, Icons::Type::toStart, Theme::text, PillButton::Style::flat },
               playButton     { {}, Icons::Type::play, Theme::play, PillButton::Style::flat },
               recordButton   { {}, Icons::Type::record, Theme::rec, PillButton::Style::flat },
               cycleButton    { {}, Icons::Type::cycle, Theme::cycle, PillButton::Style::flat };
    PillButton metronomeButton  { {}, Icons::Type::metronome, Theme::accent },
               countInButton    { {}, Icons::Type::countIn, Theme::accent },
               snapButton       { {}, Icons::Type::magnet, Theme::accent },
               lowLatencyButton { {}, Icons::Type::bolt, Theme::monitor };
    PillButton inspectorButton { {}, Icons::Type::inspector, Theme::accent };
    PillButton mixerButton  { "Mixer", Icons::Type::mixer, Theme::accent },
               exportButton { "Exportieren", Icons::Type::exportFile, Theme::accent, PillButton::Style::primary };
    juce::Label statusLabel;
    juce::TooltipWindow tooltips { this, 600 };

    struct Divider : public juce::Component
    {
        std::function<void (int)> onDrag;
        int startY = 0;
        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::bg);
            g.setColour (isMouseOverOrDragging() ? Theme::accent.withAlpha (0.6f) : Theme::line);
            g.fillRect (getLocalBounds().withSizeKeepingCentre (getWidth(), 1));
            g.setColour (Theme::textFaint);
            g.fillRoundedRectangle (getLocalBounds().toFloat().withSizeKeepingCentre (36.0f, 3.0f), 1.5f);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { startY = e.getScreenY(); if (onDrag) onDrag (0); }
        void mouseDrag (const juce::MouseEvent& e) override { if (onDrag) onDrag (e.getScreenY() - startY); }
    } divider;
    int mixerHeightAtDragStart = 0;

    bool mixerVisible = false;
    bool inspectorVisible = true;
    bool lowLatencyActive = false;
    static constexpr int toolbarHeight = 68;
    juce::Rectangle<int> transportCapsule;
    int mixerHeight = 380;
    juce::File projectRoot;
    std::vector<te::Plugin::Ptr> lowLatencyBypassed;
    std::shared_ptr<te::EditRenderer::Handle> renderHandle;
    std::unique_ptr<juce::Component> renderOverlay;
    juce::String lastTitle;

    void setEdit (std::unique_ptr<te::Edit>, bool isNew);
    void setupInputs (bool assignFirstInputToVocal);
    void importAudioFile (const juce::File&, te::AudioTrack* target, te::TimePosition start);
    void addTrack (const juce::String& name = {});
    void deleteTrack (te::AudioTrack&);
    void togglePlay();
    void toggleRecord();
    void setLowLatency (bool);
    void splitSelected();
    void rememberClipsBeforeRecording();
    void applyTakeLogic();
    std::set<te::EditItemID> clipsBeforeRecording;
    void deleteSelected();
    void updateButtons();
    void updateTitle();
    void showStatus (const juce::String&);
    void showProjectMenu();
    void showWelcome();
    void hideWelcome();
    void addToRecent (const juce::File&);
    juce::Array<juce::File> getRecentProjects();
    void startRender (te::Renderer::Parameters, std::vector<te::Renderer::Parameters> queue, juce::File revealAfter);
    juce::File getProjectsFolder() const;
    juce::PropertiesFile& getSettings();

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    int autosaveCounter = 0;
    bool selfTestMode = false;
    int statusCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioComponent)
};
