#pragma once

#include "Common.h"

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

    te::Plugin::Ptr plugin;

private:
    te::PluginList& list;
    te::AudioTrack* track;
    int index;
};

//==============================================================================
class ChannelStrip : public juce::Component, private juce::Timer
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
    juce::Slider fader { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    juce::Slider pan { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Label dbLabel;
    juce::TextButton muteButton { "M" }, soloButton { "S" };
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
