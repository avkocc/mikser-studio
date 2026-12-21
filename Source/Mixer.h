#pragma once

#include "Common.h"
#include "Widgets.h"

//==============================================================================
/** Plugin-Auswahl: Mikser, Waves, andere Hersteller, eingebaute Effekte. */
namespace PluginChooser
{
    void show (te::Edit&, juce::Component* target, std::function<void (te::Plugin::Ptr)> onCreated);
    std::function<void()>& onScanRequested();
}

//==============================================================================
class LevelMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    LevelMeter();
    ~LevelMeter() override;

    void attachTo (te::LevelMeasurer*);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override   { clipL = clipR = false; peakHoldDb = -100.0f; repaint(); }

    std::function<te::LevelMeasurer*()> measurerProvider;

private:
    te::LevelMeasurer* measurer = nullptr;
    te::LevelMeasurer::Client client;
    float levelL = -100.0f, levelR = -100.0f, peakHoldDb = -100.0f;
    int peakHoldFrames = 0;
    bool clipL = false, clipR = false;

    void timerCallback() override;
};

//==============================================================================
class PluginSlot : public juce::Component
{
public:
    PluginSlot (te::PluginList&, te::AudioTrack*, int index);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }

    te::Plugin::Ptr plugin;

private:
    te::PluginList& list;
    te::AudioTrack* track;
    int index;
};

//==============================================================================
class ChannelStrip : public juce::Component, private juce::Timer, private juce::ScrollBar::Listener
{
public:
    /** track == nullptr -> Master-Kanal */
    ChannelStrip (te::Edit&, te::AudioTrack* track, int index);

    void paint (juce::Graphics&) override;
    void resized() override;
    void rebuildSlots();

    te::AudioTrack* const track;

private:
    te::Edit& edit;
    int index;
    te::VolumeAndPanPlugin::Ptr volume;
    juce::OwnedArray<PluginSlot> slots;
    juce::Viewport slotViewport;
    juce::Component slotHolder;
    void scrollBarMoved (juce::ScrollBar*, double) override   { repaint(); }
    juce::Slider fader { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    juce::Slider pan { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Label dbLabel;
    PillButton muteButton { "M", std::nullopt, Theme::mute, PillButton::Style::round },
               soloButton { "S", std::nullopt, Theme::solo, PillButton::Style::round };
    juce::Rectangle<int> faderScaleArea, nameChipArea;
    LevelMeter meter;

    void timerCallback() override;
    juce::Colour getColour() const;
    juce::String getName() const;
};

//==============================================================================
class MixerView : public juce::Component,
                  private juce::ValueTree::Listener,
                  private juce::AsyncUpdater
{
public:
    explicit MixerView (te::Edit&);
    ~MixerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void rebuild();

private:
    te::Edit& edit;
    juce::Viewport viewport;
    juce::Component holder;
    juce::OwnedArray<ChannelStrip> strips;
    std::unique_ptr<ChannelStrip> master;

    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& c) override         { if (isRelevant (c)) triggerAsyncUpdate(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& c, int) override  { if (isRelevant (c)) triggerAsyncUpdate(); }
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override           { triggerAsyncUpdate(); }
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void handleAsyncUpdate() override  { rebuild(); }

    static bool isRelevant (const juce::ValueTree& v)
    {
        return v.hasType (te::IDs::PLUGIN) || v.hasType (te::IDs::TRACK);
    }
};

//==============================================================================
/** Logic-artiger Inspector links: Kanalzug der gewählten Spur + Master. */
class InspectorView : public juce::Component,
                      private juce::ValueTree::Listener,
                      private juce::AsyncUpdater
{
public:
    explicit InspectorView (te::Edit&);
    ~InspectorView() override;

    void setTrack (te::AudioTrack*);
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredWidth = 236;

private:
    te::Edit& edit;
    te::Track::Ptr track;
    std::unique_ptr<ChannelStrip> trackStrip, masterStrip;

    void rebuild();
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& c) override         { if (c.hasType (te::IDs::PLUGIN)) triggerAsyncUpdate(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& c, int) override  { if (c.hasType (te::IDs::PLUGIN) || c.hasType (te::IDs::TRACK)) triggerAsyncUpdate(); }
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override           { triggerAsyncUpdate(); }
    void valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id) override
    {
        if ((v.hasType (te::IDs::TRACK) && (id == te::IDs::name || id == te::IDs::colour))
            || (v.hasType (te::IDs::PLUGIN) && id == te::IDs::enabled))
            triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override  { rebuild(); }
};
