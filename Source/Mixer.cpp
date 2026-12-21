#include "Mixer.h"

static constexpr int numSlots = 4;     // mindestens so viele Slots, immer +1 freier – beliebig viele per Scrollen
static constexpr int stripWidth = 112;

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
    auto clipArea = r.removeFromTop (5.0f);
    r.removeFromTop (3.0f);

    auto toY = [&r] (float db)
    {
        auto p = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        return r.getBottom() - p * r.getHeight();
    };

    auto drawBar = [&] (juce::Rectangle<float> bar, float db, bool clip, juce::Rectangle<float> led)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (bar, 1.5f);

        juce::ColourGradient grad (Theme::rec, 0, toY (4.0f), Theme::play.darker (0.1f), 0, toY (-40.0f), false);
        grad.addColour (0.18, Theme::cycle);
        grad.addColour (0.35, Theme::play);
        g.setGradientFill (grad);

        auto top = toY (db);
        // segmentiert wie ein Hardware-Meter
        for (float y = bar.getBottom(); y > top; y -= 3.0f)
            g.fillRect (juce::Rectangle<float> (bar.getX(), juce::jmax (top, y - 2.0f), bar.getWidth(), juce::jmin (2.0f, y - top)));

        g.setColour (clip ? Theme::rec : juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (led, 1.5f);
    };

    auto w = (r.getWidth() - 2.0f) * 0.5f;
    drawBar (r.withWidth (w), levelL, clipL, clipArea.withWidth (w));
    drawBar (r.withX (r.getX() + w + 2.0f).withWidth (w), levelR, clipR, clipArea.withX (r.getX() + w + 2.0f).withWidth (w));

    if (peakHoldDb > -60.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (r.getX(), toY (peakHoldDb) - 0.5f, r.getWidth(), 1.0f));
    }
}

//==============================================================================
PluginSlot::PluginSlot (te::PluginList& l, te::AudioTrack* t, int i)
    : list (l), track (t), index (i)
{
}

void PluginSlot::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f, 1.0f);

    if (plugin == nullptr)
    {
        g.setColour (juce::Colours::black.withAlpha (isMouseOver() ? 0.2f : 0.28f));
        g.fillRoundedRectangle (r, 5.0f);

        if (isMouseOver())
        {
            g.setColour (Theme::accent.withAlpha (0.4f));
            g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
            Icons::draw (g, Icons::Type::plus, r.withSizeKeepingCentre (12.0f, 12.0f), Theme::accent, 1.6f);
        }
        return;
    }

    const bool enabled = plugin->isEnabled();
    auto col = Theme::accent2;
    bool isWaves = false;

    if (auto ext = dynamic_cast<te::ExternalPlugin*> (plugin.get()))
    {
        auto vendor = ext->getVendor().toLowerCase();
        if (vendor.startsWith ("waves"))                                    { col = juce::Colour (0xff2b6fe0); isWaves = true; }
        else if (vendor.contains ("mikser") || vendor.contains ("avko"))    col = juce::Colour (0xff7d6cff);
        else                                                                col = juce::Colour (0xff4a8f7a);
    }
    else
    {
        col = juce::Colour (0xff5b6070);
    }

    if (! enabled)
        col = Theme::panel3;

    juce::ColourGradient grad (col.brighter (0.12f), 0, r.getY(), col.darker (0.12f), 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (juce::Colours::white.withAlpha (isMouseOver() ? 0.3f : 0.12f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);

    // Power-Punkt
    auto dot = juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getX() + 8.0f, r.getCentreY() });
    g.setColour (enabled ? juce::Colour (0xff7dffb0) : Theme::textFaint);
    g.fillEllipse (dot);

    g.setColour (enabled ? juce::Colours::white : Theme::textDim);
    g.setFont (Theme::font (10.5f, Theme::Weight::semibold));
    auto name = plugin->getName();
    if (isWaves && name.startsWithIgnoreCase ("waves ")) name = name.substring (6);
    g.drawText (name, r.withTrimmedLeft (15.0f).withTrimmedRight (4.0f), juce::Justification::centredLeft, true);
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
    dbLabel.setFont (Theme::mono (11.0f));
    dbLabel.setColour (juce::Label::backgroundColourId, juce::Colours::black.withAlpha (0.45f));
    dbLabel.setColour (juce::Label::outlineColourId, juce::Colours::white.withAlpha (0.05f));
    addAndMakeVisible (dbLabel);

    if (track != nullptr)
    {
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
        slotHolder.addAndMakeVisible (s);
    }

    if (slotViewport.getViewedComponent() == nullptr)
    {
        slotViewport.setViewedComponent (&slotHolder, false);
        slotViewport.setScrollBarsShown (true, false);
        slotViewport.setScrollBarThickness (6);
        slotViewport.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, Theme::accent.withAlpha (0.6f));
        slotViewport.getVerticalScrollBar().addListener (this);
        slotViewport.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
        addAndMakeVisible (slotViewport);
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
    const bool isMaster = track == nullptr;

    juce::ColourGradient bg (isMaster ? Theme::panel3 : Theme::panel2, 0, r.getY(), (isMaster ? Theme::panel3 : Theme::panel2).darker (0.25f), 0, r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (juce::Colours::white.withAlpha (isMaster ? 0.1f : 0.05f));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);

    auto slotsTop = slotViewport.getY();
    int used = 0;
    for (auto sl : slots) if (sl->plugin != nullptr) ++used;
    juce::String caption (isMaster ? "Master-Kette" : "Inserts");
    if (used > 0) caption << "  " << used;
    Theme::drawCaps (g, caption, juce::Rectangle<int> (0, slotsTop - 16, getWidth(), 14), juce::Justification::centred, 8.5f, Theme::textFaint);

    // Hinweis, wenn weitere Slots unten versteckt sind
    if (slotHolder.getHeight() > slotViewport.getHeight())
    {
        auto hidden = slotHolder.getHeight() - slotViewport.getHeight() - slotViewport.getViewPositionY();
        if (hidden > 4)
        {
            auto b = slotViewport.getBounds().toFloat();
            juce::ColourGradient fade (juce::Colours::transparentBlack, 0, b.getBottom() - 10, Theme::accent.withAlpha (0.55f), 0, b.getBottom() + 3, false);
            g.setGradientFill (fade);
            g.fillRect (b.withTop (b.getBottom() - 2).withHeight (3.0f).reduced (8.0f, 0));
        }
    }

    // dB-Skala neben dem Fader
    if (! faderScaleArea.isEmpty())
    {
        g.setFont (Theme::mono (8.5f));
        for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
        {
            auto prop = (float) fader.valueToProportionOfLength (te::decibelsToVolumeFaderPosition (db));
            auto travel = (float) fader.getHeight() - 18.0f;   // Kappe 18px
            auto y = (float) fader.getBottom() - 9.0f - prop * travel;
            g.setColour (db == 0.0f ? Theme::text.withAlpha (0.8f) : Theme::textFaint);
            g.drawText (db > 0 ? "+" + juce::String ((int) db) : juce::String ((int) db),
                        juce::Rectangle<float> ((float) faderScaleArea.getX(), y - 5.0f, (float) faderScaleArea.getWidth(), 10.0f),
                        juce::Justification::centredRight);
        }
    }

    // Namensfeld unten in Spurfarbe (wie bei Logic)
    if (! nameChipArea.isEmpty())
    {
        auto chip = nameChipArea.toFloat();
        auto col = getColour();

        if (isMaster)
        {
            juce::ColourGradient cg (Theme::accent, chip.getX(), 0, Theme::accent2, chip.getRight(), 0, false);
            g.setGradientFill (cg);
        }
        else
        {
            juce::ColourGradient cg (col.brighter (0.1f), 0, chip.getY(), col.darker (0.1f), 0, chip.getBottom(), false);
            g.setGradientFill (cg);
        }

        g.fillRoundedRectangle (chip, 6.0f);
        g.setColour (isMaster ? juce::Colours::white : juce::Colours::black.withAlpha (0.85f));
        g.setFont (Theme::font (11.5f, Theme::Weight::semibold));
        g.drawFittedText (isMaster ? juce::String ("Stereo Out") : getName(), chip.toNearestInt().reduced (5, 0), juce::Justification::centred, 1, 0.8f);
    }
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    nameChipArea = r.removeFromBottom (24);
    r.removeFromBottom (6);

    r.removeFromTop (18);

    // Plugin-Slots: so viele wie Platz ist (Fader behält mind. ~130 px), der Rest per Scrollen
    constexpr int rowH = 22;
    const int reserved = 36 + 6 + 24 + 6 + 20 + 6 + 130 + 8;
    const int maxRows = juce::jmax (2, (r.getHeight() - reserved) / rowH);
    const int visibleRows = juce::jmin (slots.size(), maxRows);
    const bool needsScroll = slots.size() > visibleRows;

    auto slotArea = r.removeFromTop (visibleRows * rowH);
    slotViewport.setBounds (slotArea);
    const int innerW = slotArea.getWidth() - (needsScroll ? 7 : 0);
    slotHolder.setSize (innerW, slots.size() * rowH);

    for (int i = 0; i < slots.size(); ++i)
        slots[i]->setBounds (0, i * rowH, innerW, rowH - 2);

    r.removeFromTop (8);
    pan.setBounds (r.removeFromTop (36).withSizeKeepingCentre (36, 36));
    r.removeFromTop (6);

    auto bottom = r.removeFromBottom (24);
    if (track != nullptr)
    {
        muteButton.setBounds (bottom.withSizeKeepingCentre (54, 24).removeFromLeft (24));
        soloButton.setBounds (bottom.withSizeKeepingCentre (54, 24).removeFromRight (24));
    }

    r.removeFromBottom (6);
    dbLabel.setBounds (r.removeFromBottom (20).withSizeKeepingCentre (56, 20));
    r.removeFromBottom (6);

    faderScaleArea = r.removeFromLeft (22);
    auto meterArea = r.removeFromRight (14);
    meter.setBounds (meterArea);
    r.removeFromRight (4);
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

    if (master != nullptr)
    {
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRect (master->getX() - 8, 0, 1, getHeight());
    }
}

void MixerView::resized()
{
    auto r = getLocalBounds().withTrimmedTop (6).withTrimmedBottom (4);

    if (master != nullptr)
        master->setBounds (r.removeFromRight (stripWidth + 18).withTrimmedRight (8).withTrimmedLeft (10));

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

//==============================================================================
InspectorView::InspectorView (te::Edit& e) : edit (e)
{
    edit.state.addListener (this);
    rebuild();
}

InspectorView::~InspectorView()
{
    edit.state.removeListener (this);
}

void InspectorView::setTrack (te::AudioTrack* t)
{
    if (t == track.get())
        return;

    track = t;
    rebuild();
}

void InspectorView::rebuild()
{
    auto* at = dynamic_cast<te::AudioTrack*> (track.get());

    if (at != nullptr && ! te::getAudioTracks (edit).contains (at))
    {
        track = nullptr;
        at = nullptr;
    }

    trackStrip.reset();
    masterStrip.reset();

    if (at != nullptr)
    {
        trackStrip = std::make_unique<ChannelStrip> (edit, at, te::getAudioTracks (edit).indexOf (at));
        addAndMakeVisible (*trackStrip);
    }

    masterStrip = std::make_unique<ChannelStrip> (edit, nullptr, -1);
    addAndMakeVisible (*masterStrip);
    resized();
    repaint();
}

void InspectorView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::line);
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());

    auto head = getLocalBounds().removeFromTop (30).reduced (12, 0);
    Theme::drawCaps (g, "Inspector", head, juce::Justification::centredLeft);

    if (trackStrip == nullptr)
    {
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (12.0f));
        auto r = getLocalBounds().withTrimmedTop (30);
        g.drawFittedText (juce::String::fromUTF8 ("Spur anklicken,\num ihren Kanalzug\nzu sehen"),
                          r.removeFromLeft (getWidth() / 2).reduced (8), juce::Justification::centred, 3);
    }
}

void InspectorView::resized()
{
    auto r = getLocalBounds().withTrimmedTop (30).withTrimmedBottom (6).withTrimmedRight (1);
    auto w = r.getWidth() / 2;

    auto left = r.removeFromLeft (w);
    if (trackStrip != nullptr)
        trackStrip->setBounds (left);

    if (masterStrip != nullptr)
        masterStrip->setBounds (r);
}
