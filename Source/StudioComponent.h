#pragma once

#include "Common.h"
#include "Arrange.h"
#include "Mixer.h"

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
    void refreshBpm();
};

//==============================================================================
class TransportButton : public juce::Button
{
public:
    enum class Icon { toStart, play, stop, record, cycle };

    TransportButton (Icon i, juce::Colour onCol) : juce::Button ({}), icon (i), onColour (onCol) {}
    void setIcon (Icon i)   { icon = i; repaint(); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon;
    juce::Colour onColour;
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
    std::unique_ptr<TransportDisplay> display;

    juce::TextButton projectButton { "Projekt" }, importButton { "Beat laden" };
    TransportButton toStartButton { TransportButton::Icon::toStart, Theme::text },
                    playButton    { TransportButton::Icon::play, Theme::play },
                    recordButton  { TransportButton::Icon::record, Theme::rec },
                    cycleButton   { TransportButton::Icon::cycle, juce::Colour (0xfff7c948) };
    juce::TextButton metronomeButton { "Klick" }, countInButton { juce::String::fromUTF8 ("Einzähler") }, snapButton { "Raster" }, lowLatencyButton { "Low Latency" };
    juce::TextButton mixerButton { "Mixer" }, exportButton { "Exportieren" };
    juce::Label statusLabel;
    juce::TooltipWindow tooltips { this, 600 };

    bool mixerVisible = true;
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
