#include "Mixer.h"

static constexpr int numSlots = 6;
static constexpr int stripWidth = 104;

//==============================================================================
std::function<void()>& PluginChooser::onScanRequested()
{
    static std::function<void()> f;
    return f;
}

void PluginChooser::show (te::Edit& edit, juce::Component* target, std::function<void (te::Plugin::Ptr)> onCreated)
{
    auto& known = edit.engine.getPluginManager().knownPluginList;

    // Doppelte Einträge (AU + VST3) zusammenfassen – auf dem Mac AU bevorzugen
    std::map<juce::String, juce::PluginDescription> unique;

    for (auto& d : known.getTypes())
    {
        if (d.isInstrument)
            continue;

        auto key = d.manufacturerName.toLowerCase().trim() + "|" + d.name.toLowerCase().trim();
        auto it = unique.find (key);

        auto rank = [] (const juce::PluginDescription& pd)
        {
           #if JUCE_MAC
            return pd.pluginFormatName == "AudioUnit" ? 2 : (pd.pluginFormatName == "VST3" ? 1 : 0);
           #else
            return pd.pluginFormatName == "VST3" ? 2 : 1;
           #endif
        };

        if (it == unique.end() || rank (d) > rank (it->second))
            unique[key] = d;
    }

    std::vector<juce::PluginDescription> mikser, waves;
    std::map<juce::String, std::vector<juce::PluginDescription>> others;

    for (auto& [key, d] : unique)
    {
        auto man = d.manufacturerName.trim();
        auto lower = man.toLowerCase();

        if (lower.contains ("mikser") || lower.contains ("avko") || lower.contains ("fatboard") || d.name.startsWithIgnoreCase ("Mikser"))
            mikser.push_back (d);
        else if (lower.startsWith ("waves"))
            waves.push_back (d);
        else
            others[man.isEmpty() ? juce::String ("Unbekannt") : man].push_back (d);
    }

    auto byName = [] (const juce::PluginDescription& a, const juce::PluginDescription& b) { return a.name.compareNatural (b.name) < 0; };
    std::sort (mikser.begin(), mikser.end(), byName);
    std::sort (waves.begin(), waves.end(), byName);

    te::SafeSelectable<te::Edit> weakEdit (&edit);
    auto makeExternal = [weakEdit, onCreated] (juce::PluginDescription d)
    {
        return [weakEdit, onCreated, d]
        {
            if (auto e = weakEdit.get())
                if (auto p = e->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d))
                    onCreated (p);
        };
    };

    auto makeBuiltIn = [weakEdit, onCreated] (juce::String type)
    {
        return [weakEdit, onCreated, type]
        {
            if (auto e = weakEdit.get())
                if (auto p = e->getPluginCache().createNewPlugin (type, {}))
                    onCreated (p);
        };
    };

    juce::PopupMenu m;

    // Waves zuerst, weil es im Alltag die Hauptkette ist
    if (! waves.empty())
    {
        m.addSectionHeader ("Waves");
        juce::PopupMenu sub;
        juce::String lastLetter;

        for (auto& d : waves)
            sub.addItem (d.name, makeExternal (d));

        m.addSubMenu ("Waves  (" + juce::String ((int) waves.size()) + ")", sub);
    }

    m.addSectionHeader ("Mikser");
    if (mikser.empty())
    {
        m.addItem (juce::String::fromUTF8 ("Keine Mikser-Plugins gefunden – „Plugins scannen…“"), false, false, [] {});
    }
    else
    {
        for (auto& d : mikser)
            m.addItem (d.name, makeExternal (d));
    }

    if (! others.empty())
    {
        m.addSectionHeader ("Weitere");
        for (auto& [man, list] : others)
        {
            std::sort (list.begin(), list.end(), byName);
            juce::PopupMenu sub;
            for (auto& d : list)
                sub.addItem (d.name, makeExternal (d));
            m.addSubMenu (man, sub);
        }
    }

    m.addSectionHeader ("Eingebaut");
    juce::PopupMenu builtIn;
    builtIn.addItem (juce::String::fromUTF8 ("EQ (4 Bänder)"),   makeBuiltIn (te::EqualiserPlugin::xmlTypeName));
    builtIn.addItem ("Kompressor",      makeBuiltIn (te::CompressorPlugin::xmlTypeName));
    builtIn.addItem ("Reverb",          makeBuiltIn (te::ReverbPlugin::xmlTypeName));
    builtIn.addItem ("Delay",           makeBuiltIn (te::DelayPlugin::xmlTypeName));
    builtIn.addItem ("Chorus",          makeBuiltIn (te::ChorusPlugin::xmlTypeName));
    builtIn.addItem ("Phaser",          makeBuiltIn (te::PhaserPlugin::xmlTypeName));
    builtIn.addItem ("Tiefpass / Hochpass", makeBuiltIn (te::LowPassPlugin::xmlTypeName));
    builtIn.addItem ("Pitch Shift",     makeBuiltIn (te::PitchShiftPlugin::xmlTypeName));
    m.addSubMenu ("Tracktion-Effekte", builtIn);

    m.addSeparator();
    m.addItem (juce::String::fromUTF8 ("Plugins scannen…"), [] { if (onScanRequested()) onScanRequested()(); });

    auto opts = juce::PopupMenu::Options();
    if (target != nullptr)
        opts = opts.withTargetComponent (target);

    m.showMenuAsync (opts);
}

//==============================================================================
LevelMeter::LevelMeter()
{
    startTimerHz (30);
    setTooltip (juce::String::fromUTF8 ("Klicken setzt die Clip-Anzeige zurück"));
}

LevelMeter::~LevelMeter()
{
    if (measurer != nullptr && measurerProvider && measurerProvider() == measurer)
        measurer->removeClient (client);
}

void LevelMeter::attachTo (te::LevelMeasurer* m)
{
    // Ein alter Measurer (z.B. vom alten Playback-Kontext) wurde schon zerstört,
    // deshalb wird er hier bewusst nicht mehr angefasst.
    measurer = m;
    client.reset();

    if (measurer != nullptr)
        measurer->addClient (client);
}

void LevelMeter::timerCallback()
{
    if (measurerProvider)
        if (auto m = measurerProvider(); m != measurer)
            attachTo (m);

    auto decay = [] (float current, float incoming)
    {
        return incoming > current ? incoming : juce::jmax (-100.0f, current - 1.6f);
    };

    if (measurer != nullptr)
    {
        auto l = client.getAndClearAudioLevel (0).dB;
        auto r = client.getNumChannelsUsed() > 1 ? client.getAndClearAudioLevel (1).dB : l;

        if (l > 0.0f) clipL = true;
        if (r > 0.0f) clipR = true;

        levelL = decay (levelL, l);
        levelR = decay (levelR, r);
    }
    else
    {
        levelL = decay (levelL, -100.0f);
        levelR = decay (levelR, -100.0f);
    }

    auto mx = juce::jmax (levelL, levelR);
    if (mx >= peakHoldDb) { peakHoldDb = mx; peakHoldFrames = 45; }
    else if (--peakHoldFrames < 0) peakHoldDb = juce::jmax (-100.0f, peakHoldDb - 0.8f);

    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto clipArea = r.removeFromTop (6.0f);
    r.removeFromTop (2.0f);

    auto toY = [&r] (float db)
    {
        auto p = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        return r.getBottom() - p * r.getHeight();
    };

    auto drawBar = [&] (juce::Rectangle<float> bar, float db, bool clip, juce::Rectangle<float> led)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (bar, 1.5f);

        auto top = toY (db);
        juce::ColourGradient grad (Theme::rec, 0, toY (6.0f), Theme::play, 0, toY (-30.0f), false);
        grad.addColour (0.25, juce::Colour (0xfff7c948));
        g.setGradientFill (grad);
        g.fillRect (bar.withTop (top));

        g.setColour (clip ? Theme::rec : Theme::panel3);
        g.fillRoundedRectangle (led, 1.5f);
    };

    auto w = (r.getWidth() - 2.0f) * 0.5f;
    drawBar (r.withWidth (w), levelL, clipL, clipArea.withWidth (w));
    drawBar (r.withX (r.getX() + w + 2.0f).withWidth (w), levelR, clipR, clipArea.withX (r.getX() + w + 2.0f).withWidth (w));

    if (peakHoldDb > -60.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawHorizontalLine ((int) toY (peakHoldDb), r.getX(), r.getRight());
    }
}

//==============================================================================
PluginSlot::PluginSlot (te::PluginList& l, te::AudioTrack* t, int i)
    : list (l), track (t), index (i)
{
}

void PluginSlot::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);

    if (plugin == nullptr)
    {
        g.setColour (Theme::panel.withAlpha (0.8f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Theme::textDim.withAlpha (isMouseOver() ? 0.9f : 0.35f));
        g.setFont (Theme::font (10.5f));
        g.drawText (isMouseOver() ? "+ Plugin" : "", r, juce::Justification::centred);
        return;
    }

    const bool enabled = plugin->isEnabled();
    auto col = enabled ? Theme::accent2 : Theme::panel3;

    if (auto ext = dynamic_cast<te::ExternalPlugin*> (plugin.get()))
        if (ext->getVendor().startsWithIgnoreCase ("waves"))
            col = enabled ? juce::Colour (0xff2f6fd1) : Theme::panel3;

    g.setColour (col);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (enabled ? juce::Colours::white : Theme::textDim);
    g.setFont (Theme::font (10.5f, true));
    g.drawText (plugin->getName(), r.reduced (4.0f, 0), juce::Justification::centredLeft, true);
}

void PluginSlot::mouseDown (const juce::MouseEvent& e)
{
    auto safe = juce::Component::SafePointer<PluginSlot> (this);
    auto& edit = list.getEdit();
    te::Plugin::Ptr p = plugin;
    auto* listPtr = &list;
    auto* trackPtr = track;

    // Einfügeposition: hinter den vorhandenen Effekten, vor Lautstärke/Meter
    auto insertIndexFor = [listPtr, trackPtr] (te::Plugin* replacing) -> int
    {
        auto all = listPtr->getPlugins();
        if (replacing != nullptr)
            return all.indexOf (te::Plugin::Ptr (replacing));

        int pos = 0;
        auto inserts = Helpers::getInsertPlugins (*listPtr, trackPtr);
        for (int i = 0; i < all.size(); ++i)
            if (inserts.contains (all[i].get()))
                pos = i + 1;

        return pos;
    };

    auto insertNew = [listPtr, insertIndexFor, &edit] (te::Plugin* replacing)
    {
        te::Plugin::Ptr old (replacing);

        PluginChooser::show (edit, nullptr, [listPtr, insertIndexFor, old] (te::Plugin::Ptr newPlugin)
        {
            auto idx = insertIndexFor (old.get());

            if (old != nullptr)
            {
                old->deleteFromParent();
                idx = juce::jmax (0, idx);
            }

            listPtr->insertPlugin (newPlugin, idx, nullptr);
            newPlugin->showWindowExplicitly();
        });
    };

    if (p == nullptr)
    {
        insertNew (nullptr);
        return;
    }

    if (e.mods.isAltDown())
    {
        p->setEnabled (! p->isEnabled());
        repaint();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addSectionHeader (p->getName());
        m.addItem (juce::String::fromUTF8 ("Fenster öffnen"), [p] { p->showWindowExplicitly(); });
        m.addItem (p->isEnabled() ? juce::String::fromUTF8 ("Bypass  (⌥-Klick)") : juce::String::fromUTF8 ("Bypass aufheben  (⌥-Klick)"), [p, safe]
        {
            p->setEnabled (! p->isEnabled());
            if (safe != nullptr) safe->repaint();
        });
        m.addItem (juce::String::fromUTF8 ("Ersetzen…"), [insertNew, p] { insertNew (p.get()); });
        m.addSeparator();
        m.addItem ("Entfernen", [p] { p->deleteFromParent(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        return;
    }
}

void PluginSlot::mouseUp (const juce::MouseEvent& e)
{
    if (plugin != nullptr && ! e.mods.isPopupMenu() && ! e.mods.isAltDown() && ! e.mouseWasDraggedSinceMouseDown())
        plugin->showWindowExplicitly();
}

//==============================================================================
ChannelStrip::ChannelStrip (te::Edit& e, te::AudioTrack* t, int i)
    : track (t), edit (e), index (i)
{
    volume = track != nullptr ? track->getVolumePlugin() : edit.getMasterVolumePlugin();

    fader.setRange (0.0, 1.0);
    fader.setDoubleClickReturnValue (true, te::decibelsToVolumeFaderPosition (0.0f));
    fader.setColour (juce::Slider::trackColourId, getColour());
    fader.setTooltip ("Doppelklick = 0 dB");
    fader.onValueChange = [this]
    {
        if (volume != nullptr)
            volume->setSliderPos ((float) fader.getValue());
    };
    addAndMakeVisible (fader);

    pan.setRange (-1.0, 1.0);
    pan.setDoubleClickReturnValue (true, 0.0);
    pan.setColour (juce::Slider::rotarySliderFillColourId, getColour());
    pan.setTooltip (juce::String::fromUTF8 ("Panorama – Doppelklick = Mitte"));
    pan.onValueChange = [this]
    {
        if (volume != nullptr)
            volume->setPan ((float) pan.getValue());
    };
    addAndMakeVisible (pan);

    dbLabel.setJustificationType (juce::Justification::centred);
    dbLabel.setFont (Theme::font (11.0f, true));
    dbLabel.setColour (juce::Label::backgroundColourId, juce::Colours::black.withAlpha (0.35f));
    addAndMakeVisible (dbLabel);

    if (track != nullptr)
    {
        muteButton.setColour (juce::TextButton::buttonOnColourId, Theme::mute);
        soloButton.setColour (juce::TextButton::buttonOnColourId, Theme::solo);
        soloButton.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        muteButton.onClick = [this] { track->setMute (! track->isMuted (false)); };
        soloButton.onClick = [this] { track->setSolo (! track->isSolo (false)); };
        addAndMakeVisible (muteButton);
        addAndMakeVisible (soloButton);

        te::Plugin::Ptr meterPlugin (track->getLevelMeterPlugin());
        meter.measurerProvider = [meterPlugin]() -> te::LevelMeasurer*
        {
            if (auto lm = dynamic_cast<te::LevelMeterPlugin*> (meterPlugin.get()))
                return &lm->measurer;
            return nullptr;
        };
    }
    else
    {
        te::SafeSelectable<te::Edit> weak (&edit);
        meter.measurerProvider = [weak]() -> te::LevelMeasurer*
        {
            if (auto ed = weak.get())
                if (auto epc = ed->getCurrentPlaybackContext())
                    return &epc->masterLevels;
            return nullptr;
        };
    }

    addAndMakeVisible (meter);

    for (auto* c : std::initializer_list<juce::Component*> { &fader, &pan, &muteButton, &soloButton })
    {
        c->setWantsKeyboardFocus (false);
        c->setMouseClickGrabsKeyboardFocus (false);
    }

    rebuildSlots();
    timerCallback();
    startTimerHz (20);
}

juce::Colour ChannelStrip::getColour() const
{
    return track != nullptr ? track->getColour() : Theme::accent;
}

juce::String ChannelStrip::getName() const
{
    return track != nullptr ? track->getName() : juce::String ("Master");
}

void ChannelStrip::rebuildSlots()
{
    slots.clear();

    auto& list = track != nullptr ? track->pluginList : edit.getMasterPluginList();
    auto inserts = Helpers::getInsertPlugins (list, track);
    auto count = juce::jmax (numSlots, inserts.size() + 1);

    for (int i = 0; i < count; ++i)
    {
        auto s = slots.add (new PluginSlot (list, track, i));
        s->plugin = inserts[i];
        addAndMakeVisible (s);
    }

    resized();
}

void ChannelStrip::timerCallback()
{
    if (volume != nullptr)
    {
        if (! fader.isMouseButtonDown())
            fader.setValue (volume->getSliderPos(), juce::dontSendNotification);
        if (! pan.isMouseButtonDown())
            pan.setValue (volume->getPan(), juce::dontSendNotification);

        auto db = volume->getVolumeDb();
        dbLabel.setText (db <= -96.0f ? juce::String (juce::String::fromUTF8 ("-∞")) : juce::String (db, 1), juce::dontSendNotification);
    }

    if (track != nullptr)
    {
        muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
        soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);
    }
}

void ChannelStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f, 0.0f);
    g.setColour (track == nullptr ? Theme::panel3 : Theme::panel2);
    g.fillRoundedRectangle (r, 6.0f);

    auto top = r.removeFromTop (26.0f);
    g.setColour (getColour());
    g.fillRoundedRectangle (top.removeFromTop (4.0f).reduced (6.0f, 0), 2.0f);

    g.setColour (Theme::text);
    g.setFont (Theme::font (12.0f, true));
    g.drawText (getName(), top.reduced (6.0f, 0).toNearestInt(), juce::Justification::centred, true);

    g.setColour (Theme::textDim);
    g.setFont (Theme::font (9.5f, true));
    auto slotsTop = slots.isEmpty() ? 0 : slots.getFirst()->getY();
    g.drawText (track == nullptr ? "MASTER-KETTE" : "INSERTS", 0, slotsTop - 13, getWidth(), 12, juce::Justification::centred);
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced (9, 0);
    r.removeFromTop (26 + 14);

    for (auto s : slots)
    {
        if (r.getHeight() < 200)
        {
            s->setVisible (false);
            continue;
        }

        s->setVisible (true);
        s->setBounds (r.removeFromTop (20));
        r.removeFromTop (2);
    }

    r.removeFromTop (6);
    pan.setBounds (r.removeFromTop (38).withSizeKeepingCentre (38, 38));
    r.removeFromTop (4);

    auto bottom = r.removeFromBottom (24);
    if (track != nullptr)
    {
        auto half = bottom.getWidth() / 2;
        muteButton.setBounds (bottom.removeFromLeft (half).reduced (2, 0));
        soloButton.setBounds (bottom.reduced (2, 0));
    }

    r.removeFromBottom (6);
    dbLabel.setBounds (r.removeFromBottom (18).reduced (6, 0));
    r.removeFromBottom (4);

    auto meterArea = r.removeFromRight (16);
    meter.setBounds (meterArea);
    fader.setBounds (r);
}

//==============================================================================
MixerView::MixerView (te::Edit& e) : edit (e)
{
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (10);
    edit.state.addListener (this);
    rebuild();
}

MixerView::~MixerView()
{
    edit.state.removeListener (this);
}

void MixerView::valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id)
{
    if ((v.hasType (te::IDs::TRACK) && (id == te::IDs::name || id == te::IDs::colour))
        || (v.hasType (te::IDs::PLUGIN) && id == te::IDs::enabled))
        triggerAsyncUpdate();
}

void MixerView::rebuild()
{
    strips.clear();
    master.reset();

    int i = 0;
    for (auto t : te::getAudioTracks (edit))
        holder.addAndMakeVisible (strips.add (new ChannelStrip (edit, t, i++)));

    master = std::make_unique<ChannelStrip> (edit, nullptr, -1);
    addAndMakeVisible (*master);
    resized();
}

void MixerView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    g.setColour (Theme::line);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
}

void MixerView::resized()
{
    auto r = getLocalBounds().withTrimmedTop (6).withTrimmedBottom (4);

    if (master != nullptr)
        master->setBounds (r.removeFromRight (stripWidth + 16).withTrimmedRight (8));

    viewport.setBounds (r);
    auto h = r.getHeight() - (viewport.canScrollHorizontally() ? 10 : 0);
    holder.setSize (juce::jmax (r.getWidth(), strips.size() * stripWidth + 8), h);

    int x = 4;
    for (auto s : strips)
    {
        s->setBounds (x, 0, stripWidth, h);
        x += stripWidth;
    }
}
