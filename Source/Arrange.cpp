#include "Arrange.h"

//==============================================================================
namespace
{
    te::InputDeviceInstance* getInputFor (te::AudioTrack& t)
    {
        for (auto in : t.edit.getAllInputDevices())
            if (in->getInputDevice().getDeviceType() == te::InputDevice::waveDevice && te::isOnTargetTrack (*in, t, 0))
                return in;

        return nullptr;
    }

    bool isArmed (te::AudioTrack& t)
    {
        if (auto in = getInputFor (t))
            return in->isRecordingEnabled (t.itemID);

        return false;
    }

    void drawGrid (juce::Graphics& g, ArrangeView& a, juce::Rectangle<int> area, bool strong)
    {
        auto& ts = a.edit.tempoSequence;
        auto t1 = a.view.xToTime (0.0f);
        auto t2 = a.view.xToTime ((float) area.getWidth());

        auto beatsPerBar = juce::jmax (1, ts.getTimeSigAt (t1).numerator.get());
        auto barPx = a.view.pixelsPerSecond * 60.0 / juce::jmax (1.0, ts.getBpmAt (t1)) * beatsPerBar;
        const bool drawBeats = barPx > 90.0;

        auto b1 = (int) std::floor (ts.toBeats (t1).inBeats());
        auto b2 = (int) std::ceil (ts.toBeats (t2).inBeats());
        int barStep = barPx < 18.0 ? 8 : (barPx < 36.0 ? 4 : (barPx < 60.0 ? 2 : 1));

        for (int b = juce::jmax (0, b1); b <= b2; ++b)
        {
            const bool isBar = (b % beatsPerBar) == 0;
            const int barIndex = b / beatsPerBar;

            if (! isBar && ! drawBeats)
                continue;

            if (isBar && (barIndex % barStep) != 0)
                continue;

            auto x = a.view.timeToX (ts.toTime (te::BeatPosition::fromBeats (b))) + (float) area.getX();
            g.setColour (isBar ? Theme::line.withAlpha (strong ? 0.9f : 0.55f) : Theme::line.withAlpha (0.25f));
            g.drawVerticalLine ((int) x, (float) area.getY(), (float) area.getBottom());
        }
    }
}

//==============================================================================
ClipComponent::ClipComponent (ArrangeView& a, te::Clip::Ptr c)
    : clip (c), arrange (a)
{
    updateThumbnail();
}

void ClipComponent::updateThumbnail()
{
    if (auto wac = dynamic_cast<te::WaveAudioClip*> (clip.get()))
    {
        te::AudioFile af (wac->getPlaybackFile());

        if (af.isValid())
        {
            if (thumbnail == nullptr)
                thumbnail = std::make_unique<te::SmartThumbnail> (wac->edit.engine, af, *this, &wac->edit);
            else if (af.getFile() != thumbnailFile)
                thumbnail->setNewFile (af);

            thumbnailFile = af.getFile();
        }
    }
}

int ClipComponent::countOverlappingTakes() const
{
    int n = 0;

    if (auto ct = clip->getClipTrack())
        for (auto other : ct->getClips())
            if (other != clip.get() && other->getPosition().time.overlaps (clip->getPosition().time))
                ++n;

    return n + juce::jmax (0, clip->getNumTakes (false) - 1);
}

void ClipComponent::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f, 1.0f);
    auto trackCol = clip->getClipTrack() != nullptr ? clip->getClipTrack()->getColour() : Theme::accent;
    const bool selected = arrange.selection.isSelected (clip.get());
    const bool muted = clip->isMuted();

    auto body = trackCol.withAlpha (muted ? 0.10f : 0.26f);
    g.setColour (body);
    g.fillRoundedRectangle (r, 5.0f);

    auto header = r.withHeight (16.0f);
    g.setColour (trackCol.withAlpha (muted ? 0.25f : 0.75f));
    g.fillRoundedRectangle (header, 5.0f);
    g.fillRect (header.withTrimmedTop (8.0f));

    g.setColour (muted ? Theme::textDim : juce::Colours::black.withAlpha (0.85f));
    g.setFont (Theme::font (11.5f, true));
    auto title = clip->getName();
    if (muted) title << "  (stumm)";
    g.drawText (title, header.reduced (6.0f, 0).toNearestInt(), juce::Justification::centredLeft, true);

    // Takes-Hinweis
    if (auto n = countOverlappingTakes(); n > 0)
    {
        auto badge = header.removeFromRight (56.0f).reduced (3.0f, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (badge, 4.0f);
        g.setColour (juce::Colours::white);
        g.setFont (Theme::font (10.0f, true));
        g.drawText (juce::String (n + 1) + " Takes", badge, juce::Justification::centred);
    }

    // Wellenform
    if (thumbnail != nullptr)
    {
        if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
        {
            auto area = getLocalBounds().withTrimmedTop (17).reduced (0, 3);
            auto pos = clip->getPosition();
            auto speed = acb->getSpeedRatio();

            // sichtbarer Ausschnitt in Quell-Zeit umrechnen
            auto visLeft = juce::jmax (0, -getX());
            auto visRight = juce::jmin (getWidth(), (getParentWidth() > 0 ? getParentWidth() : getWidth()) - getX());

            if (visRight > visLeft)
            {
                auto tStart = arrange.view.xToTime ((float) (getX() + visLeft));
                auto tEnd = arrange.view.xToTime ((float) (getX() + visRight));
                auto srcStart = ((tStart - pos.getStart()) + pos.getOffset()) * speed;
                auto srcEnd = ((tEnd - pos.getStart()) + pos.getOffset()) * speed;

                g.setColour ((muted ? Theme::textDim : trackCol.brighter (0.5f)).withAlpha (muted ? 0.35f : 0.9f));
                auto gain = juce::Decibels::decibelsToGain (acb->getGainDB());
                auto drawArea = area.withX (visLeft).withWidth (visRight - visLeft);

                if (thumbnail->isGeneratingProxy())
                {
                    g.setFont (Theme::font (11.0f));
                    g.drawText (juce::String::fromUTF8 ("Wellenform wird berechnet…"), drawArea, juce::Justification::centred);
                }
                else
                {
                    thumbnail->drawChannels (g, drawArea,
                                             te::TimeRange (te::TimePosition::fromSeconds (srcStart.inSeconds()),
                                                            te::TimePosition::fromSeconds (srcEnd.inSeconds())),
                                             (float) gain);
                }
            }

            // Fades zeichnen
            auto fadeIn = acb->getFadeIn().inSeconds() * arrange.view.pixelsPerSecond;
            auto fadeOut = acb->getFadeOut().inSeconds() * arrange.view.pixelsPerSecond;
            auto fr = r.withTrimmedTop (16.0f);

            g.setColour (juce::Colours::black.withAlpha (0.35f));

            if (fadeIn > 1.0)
            {
                juce::Path p;
                p.startNewSubPath (fr.getX(), fr.getY());
                p.lineTo (fr.getX() + (float) fadeIn, fr.getY());
                p.quadraticTo (fr.getX(), fr.getY(), fr.getX(), fr.getBottom());
                p.closeSubPath();
                g.fillPath (p);
            }

            if (fadeOut > 1.0)
            {
                juce::Path p;
                p.startNewSubPath (fr.getRight(), fr.getY());
                p.lineTo (fr.getRight() - (float) fadeOut, fr.getY());
                p.quadraticTo (fr.getRight(), fr.getY(), fr.getRight(), fr.getBottom());
                p.closeSubPath();
                g.fillPath (p);
            }

            // Fade-Griffe
            g.setColour (juce::Colours::white.withAlpha (0.7f));
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ fr.getX() + (float) fadeIn + 4.0f, fr.getY() + 4.0f }));
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ fr.getRight() - (float) fadeOut - 4.0f, fr.getY() + 4.0f }));
        }
    }

    g.setColour (selected ? juce::Colours::white : trackCol.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 5.0f, selected ? 2.0f : 1.0f);
}

ClipComponent::DragMode ClipComponent::getModeFor (juce::Point<int> p) const
{
    const int edge = juce::jmin (8, getWidth() / 4);

    if (p.y >= 16 && p.y < 30)
    {
        if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
        {
            auto fi = (int) (acb->getFadeIn().inSeconds() * arrange.view.pixelsPerSecond);
            auto fo = (int) (acb->getFadeOut().inSeconds() * arrange.view.pixelsPerSecond);

            if (std::abs (p.x - (fi + 4)) <= 7)                return DragMode::fadeIn;
            if (std::abs (p.x - (getWidth() - fo - 4)) <= 7)   return DragMode::fadeOut;
        }
    }

    if (p.x < edge)                 return DragMode::trimStart;
    if (p.x > getWidth() - edge)    return DragMode::trimEnd;
    return DragMode::move;
}

void ClipComponent::mouseMove (const juce::MouseEvent& e)
{
    switch (getModeFor (e.getPosition()))
    {
        case DragMode::trimStart:
        case DragMode::trimEnd:   setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case DragMode::fadeIn:
        case DragMode::fadeOut:   setMouseCursor (juce::MouseCursor::PointingHandCursor); break;
        default:                  setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

void ClipComponent::mouseDown (const juce::MouseEvent& e)
{
    arrange.selection.selectOnly (clip.get());

    if (auto at = dynamic_cast<te::AudioTrack*> (clip->getClipTrack()))
        arrange.selectTrack (at);

    repaint();

    if (e.mods.isPopupMenu())
    {
        dragMode = DragMode::none;
        showMenu();
        return;
    }

    // Klick auf den Takes-Hinweis
    if (e.y < 16 && e.x > getWidth() - 60 && countOverlappingTakes() > 0)
    {
        dragMode = DragMode::none;
        showMenu();
        return;
    }

    dragMode = getModeFor (e.getPosition());
    dragStartPos = clip->getPosition();
    dragDidChange = false;

    if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
    {
        dragStartFadeIn = acb->getFadeIn();
        dragStartFadeOut = acb->getFadeOut();
    }

    arrange.edit.getUndoManager().beginNewTransaction ("Region bearbeiten");
}

void ClipComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none || ! e.mouseWasDraggedSinceMouseDown())
        return;

    auto& view = arrange.view;
    auto delta = te::TimeDuration::fromSeconds (e.getDistanceFromDragStartX() / view.pixelsPerSecond);
    const bool snap = view.snapToGrid && ! e.mods.isAltDown();
    auto& ed = arrange.edit;
    dragDidChange = true;

    switch (dragMode)
    {
        case DragMode::move:
        {
            auto newStart = Helpers::snap (ed, te::TimePosition::fromSeconds (juce::jmax (0.0, (dragStartPos.getStart() + delta).inSeconds())), snap);
            clip->setStart (newStart, false, true);
            break;
        }
        case DragMode::trimStart:
        {
            auto newStart = Helpers::snap (ed, dragStartPos.getStart() + delta, snap);
            auto minStart = dragStartPos.getStart() - dragStartPos.getOffset();   // nicht vor den Dateianfang
            newStart = juce::jlimit (juce::jmax (te::TimePosition(), minStart), dragStartPos.getEnd() - 0.05s, newStart);
            auto newOffset = dragStartPos.getOffset() + (newStart - dragStartPos.getStart());
            clip->setPosition ({ { newStart, dragStartPos.getEnd() }, newOffset });
            break;
        }
        case DragMode::trimEnd:
        {
            auto newEnd = Helpers::snap (ed, dragStartPos.getEnd() + delta, snap);
            auto maxEnd = dragStartPos.getEnd() + 3600s;

            if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
                maxEnd = dragStartPos.getStart() - dragStartPos.getOffset()
                           + te::TimeDuration::fromSeconds (acb->getSourceLength().inSeconds() / juce::jmax (0.01, acb->getSpeedRatio()));

            newEnd = juce::jlimit (dragStartPos.getStart() + 0.05s, maxEnd, newEnd);
            clip->setPosition ({ { dragStartPos.getStart(), newEnd }, dragStartPos.getOffset() });
            break;
        }
        case DragMode::fadeIn:
            if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
                acb->setFadeIn (te::TimeDuration::fromSeconds (juce::jlimit (0.0, clip->getPosition().getLength().inSeconds() * 0.9,
                                                                             (dragStartFadeIn + delta).inSeconds())));
            break;
        case DragMode::fadeOut:
            if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
                acb->setFadeOut (te::TimeDuration::fromSeconds (juce::jlimit (0.0, clip->getPosition().getLength().inSeconds() * 0.9,
                                                                              (dragStartFadeOut - delta).inSeconds())));
            break;
        case DragMode::none:
            break;
    }

    if (auto p = getParentComponent())
        p->resized();

    repaint();
}

void ClipComponent::mouseUp (const juce::MouseEvent& e)
{
    // Klick ohne Ziehen auf eine Region: Playhead bleibt, nur Auswahl
    juce::ignoreUnused (e);
    dragMode = DragMode::none;
}

void ClipComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    auto& transport = arrange.edit.getTransport();
    transport.setPosition (clip->getPosition().getStart());
}

void ClipComponent::showMenu()
{
    juce::PopupMenu m;
    auto safeThis = juce::Component::SafePointer<ClipComponent> (this);
    auto c = clip;
    auto& ed = arrange.edit;

    auto ct = c->getClipTrack();
    auto playPos = ed.getTransport().getPosition();

    // --- Takes ---------------------------------------------------------------
    juce::PopupMenu takes;
    juce::Array<te::Clip*> overlapping;
    overlapping.add (c.get());

    if (ct != nullptr)
        for (auto other : ct->getClips())
            if (other != c.get() && other->getPosition().time.overlaps (c->getPosition().time))
                overlapping.add (other);

    if (overlapping.size() > 1)
    {
        std::sort (overlapping.begin(), overlapping.end(), [] (te::Clip* a, te::Clip* b) { return a->getName() < b->getName(); });

        for (auto take : overlapping)
        {
            te::Clip::Ptr takePtr (take);
            takes.addItem (take->getName(), true, ! take->isMuted(), [takePtr, ct, &ed]
            {
                ed.getUndoManager().beginNewTransaction (juce::String::fromUTF8 ("Take wählen"));

                for (auto other : ct->getClips())
                    if (other != takePtr.get() && other->getPosition().time.overlaps (takePtr->getPosition().time))
                        other->setMuted (true);

                takePtr->setMuted (false);
            });
        }
    }

    if (c->hasAnyTakes())
    {
        auto descs = c->getTakeDescriptions();

        if (takes.getNumItems() > 0)
            takes.addSeparator();

        for (int i = 0; i < descs.size(); ++i)
            takes.addItem ("Loop-Take " + juce::String (i + 1), true, c->getCurrentTake() == i, [c, i] { c->setCurrentTake (i); });
    }

    if (takes.getNumItems() > 0)
    {
        m.addSectionHeader ("Takes");
        m.addSubMenu (juce::String::fromUTF8 ("Take wählen"), takes);
        m.addSeparator();
    }

    // --- Bearbeiten ---------------------------------------------------------
    const bool canSplit = c->getPosition().time.contains (playPos) && playPos > c->getPosition().getStart();
    m.addItem ("Am Playhead teilen  (S)", canSplit, false, [c, playPos, &ed]
    {
        ed.getUndoManager().beginNewTransaction ("Teilen");
        if (auto t = c->getClipTrack())
            t->splitClip (*c, playPos);
    });

    m.addItem (c->isMuted() ? "Stumm aufheben" : "Stumm schalten", [c, &ed]
    {
        ed.getUndoManager().beginNewTransaction ("Stumm");
        c->setMuted (! c->isMuted());
    });

    if (auto acb = dynamic_cast<te::AudioClipBase*> (c.get()))
    {
        juce::PopupMenu gain;
        te::AudioClipBase::Ptr a (acb);

        for (float d : { 6.0f, 3.0f, 1.0f, -1.0f, -3.0f, -6.0f })
            gain.addItem ((d > 0 ? "+" : "") + juce::String (d, 0) + " dB", [a, d, &ed]
            {
                ed.getUndoManager().beginNewTransaction ("Region-Gain");
                a->setGainDB (juce::jlimit (-60.0f, 24.0f, a->getGainDB() + d));
            });

        gain.addSeparator();
        gain.addItem (juce::String::fromUTF8 ("Auf 0 dB zurücksetzen"), [a] { a->setGainDB (0.0f); });
        m.addSubMenu (juce::String::fromUTF8 ("Region-Lautstärke  (") + juce::String (acb->getGainDB(), 1) + " dB)", gain);

        m.addItem ("Kurze Fades setzen (10 ms)", [a, &ed]
        {
            ed.getUndoManager().beginNewTransaction ("Fades");
            a->setFadeIn (0.01s);
            a->setFadeOut (0.01s);
        });
        m.addItem ("Fades entfernen", [a] { a->setFadeIn ({}); a->setFadeOut ({}); });
    }

    m.addSeparator();
    m.addItem (juce::String::fromUTF8 ("Löschen  (⌫)"), [c, &ed]
    {
        ed.getUndoManager().beginNewTransaction (juce::String::fromUTF8 ("Region löschen"));
        c->removeFromParent();
    });

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safeThis] (int)
    {
        if (safeThis != nullptr)
            safeThis->repaint();
    });
}

//==============================================================================
RecordingClipComponent::RecordingClipComponent (ArrangeView& a, te::AudioTrack& t)
    : arrange (a), track (t)
{
    setInterceptsMouseClicks (false, false);

    for (auto idi : t.edit.getEditInputDevices().getDevicesForTargetTrack (t))
    {
        punchInTime = idi->getPunchInTime (t.itemID);

        if (idi->getRecordingFile (t.itemID).exists())
            thumbnail = t.edit.engine.getRecordingThumbnailManager().getThumbnailFor (idi->getRecordingFile (t.itemID));
    }

    startTimerHz (20);
    timerCallback();
}

void RecordingClipComponent::timerCallback()
{
    auto& edit = track.edit;

    if (thumbnail == nullptr)
        for (auto idi : edit.getEditInputDevices().getDevicesForTargetTrack (track))
            if (idi->getRecordingFile (track.itemID).exists())
                thumbnail = edit.engine.getRecordingThumbnailManager().getThumbnailFor (idi->getRecordingFile (track.itemID));

    if (auto epc = edit.getTransport().getCurrentPlaybackContext())
    {
        auto t1 = punchInTime >= 0s ? punchInTime : edit.getTransport().getTimeWhenStarted();
        auto t2 = juce::jmax (t1, epc->getUnloopedPosition());

        if (epc->isLooping())
        {
            auto loop = epc->getLoopTimes();
            if (t2 >= loop.getEnd())
            {
                t1 = juce::jmin (t1, loop.getStart());
                t2 = loop.getEnd();
            }
        }

        auto x1 = (int) arrange.view.timeToX (t1);
        auto x2 = (int) arrange.view.timeToX (t2);

        if (auto p = getParentComponent())
            setBounds (x1, 0, juce::jmax (2, x2 - x1), p->getHeight());

        repaint();
    }
}

void RecordingClipComponent::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f, 1.0f);
    g.setColour (Theme::rec.withAlpha (0.28f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Theme::rec.withAlpha (0.85f));
    g.fillRoundedRectangle (r.withHeight (16.0f), 5.0f);
    g.setColour (juce::Colours::white);
    g.setFont (Theme::font (11.5f, true));
    g.drawText (juce::String::fromUTF8 ("●  Aufnahme"), r.withHeight (16.0f).reduced (6.0f, 0).toNearestInt(), juce::Justification::centredLeft, true);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    if (thumbnail != nullptr && thumbnail->thumb != nullptr)
    {
        auto len = thumbnail->thumb->getTotalLength();
        auto shown = getWidth() / arrange.view.pixelsPerSecond;
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        thumbnail->thumb->drawChannels (g, getLocalBounds().withTrimmedTop (17).reduced (0, 3),
                                        juce::jmax (0.0, len - shown), len, 1.0f);
    }
}

//==============================================================================
TrackHeader::TrackHeader (ArrangeView& a, te::AudioTrack& t, int i)
    : track (t), arrange (a), index (i)
{
    name.setText (track.getName(), juce::dontSendNotification);
    name.setFont (Theme::font (14.0f, true));
    name.setEditable (false, true, false);
    name.setColour (juce::Label::textColourId, Theme::text);
    name.onTextChange = [this] { track.setName (name.getText()); };
    name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (name);

    for (auto* b : { &armButton, &monButton, &muteButton, &soloButton, &inputButton })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (false);
        b->setWantsKeyboardFocus (false);   // Leertaste soll immer Play/Stop sein
        b->setMouseClickGrabsKeyboardFocus (false);
    }

    armButton.setColour (juce::TextButton::buttonOnColourId, Theme::rec);
    monButton.setColour (juce::TextButton::buttonOnColourId, Theme::monitor);
    muteButton.setColour (juce::TextButton::buttonOnColourId, Theme::mute);
    soloButton.setColour (juce::TextButton::buttonOnColourId, Theme::solo);
    soloButton.setColour (juce::TextButton::textColourOnId, juce::Colours::black);

    armButton.setTooltip ("Aufnahmebereit (R)");
    monButton.setTooltip (juce::String::fromUTF8 ("Eingang immer abhören – sonst nur, wenn aufnahmebereit"));
    muteButton.setTooltip ("Stumm");
    soloButton.setTooltip ("Solo");
    inputButton.setTooltip (juce::String::fromUTF8 ("Eingang wählen"));

    armButton.onClick = [this]
    {
        if (auto in = getInputFor (track))
        {
            in->setRecordingEnabled (track.itemID, ! in->isRecordingEnabled (track.itemID));
        }
        else
        {
            showInputMenu();
        }

        refresh();
    };

    monButton.onClick = [this]
    {
        if (auto in = getInputFor (track))
        {
            auto& dev = in->getInputDevice();
            dev.setMonitorMode (dev.getMonitorMode() == te::InputDevice::MonitorMode::on
                                    ? te::InputDevice::MonitorMode::automatic
                                    : te::InputDevice::MonitorMode::on);
        }

        refresh();
    };

    muteButton.onClick = [this] { track.setMute (! track.isMuted (false)); refresh(); };
    soloButton.onClick = [this] { track.setSolo (! track.isSolo (false)); refresh(); };
    inputButton.onClick = [this] { showInputMenu(); };

    refresh();
    startTimerHz (24);
}

TrackHeader::~TrackHeader()
{
    if (auto lmp = dynamic_cast<te::LevelMeterPlugin*> (meterPlugin.get()))
        lmp->measurer.removeClient (meterClient);
}

void TrackHeader::refresh()
{
    auto in = getInputFor (track);
    armButton.setToggleState (isArmed (track), juce::dontSendNotification);
    monButton.setToggleState (in != nullptr && in->getInputDevice().getMonitorMode() == te::InputDevice::MonitorMode::on,
                              juce::dontSendNotification);
    monButton.setEnabled (in != nullptr);
    muteButton.setToggleState (track.isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track.isSolo (false), juce::dontSendNotification);
    inputButton.setButtonText (in != nullptr ? in->getInputDevice().getAliasOrName() : juce::String ("Kein Eingang"));

    if (name.getText() != track.getName() && ! name.isBeingEdited())
        name.setText (track.getName(), juce::dontSendNotification);

    repaint();
}

void TrackHeader::timerCallback()
{
    float target = 0.0f;

    // Spurpegel (nach Fader) als dezente Leiste anzeigen
    if (auto lmp = track.getLevelMeterPlugin())
    {
        if (! meterClientAdded)
        {
            lmp->measurer.addClient (meterClient);
            meterPlugin = lmp;
            meterClientAdded = true;
        }

        auto l = meterClient.getAndClearAudioLevel (0).dB;
        auto r = meterClient.getAndClearAudioLevel (1).dB;
        target = juce::jlimit (0.0f, 1.0f, (juce::jmax (l, r) + 60.0f) / 66.0f);
    }

    inputLevel = target > inputLevel ? target : inputLevel * 0.85f;
    repaint (0, getHeight() - 5, getWidth(), 5);
}

void TrackHeader::paint (juce::Graphics& g)
{
    const bool selected = arrange.getSelectedTrack() == &track;
    auto r = getLocalBounds();

    g.setColour (selected ? Theme::panel3 : Theme::panel2);
    g.fillRect (r);
    g.setColour (Theme::line);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());

    g.setColour (track.getColour());
    g.fillRect (r.removeFromLeft (5).reduced (0, 1));

    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.0f));
    g.drawText (juce::String (index + 1), juce::Rectangle<int> (8, 8, 18, 18), juce::Justification::centred);

    // Pegel-Leiste
    auto meter = juce::Rectangle<float> (10.0f, (float) getHeight() - 6.0f, (float) (getWidth() - 20), 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (meter, 1.5f);
    g.setColour (inputLevel > 0.95f ? Theme::rec : Theme::play.withAlpha (0.85f));
    g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * inputLevel), 1.5f);
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (8, 6).withTrimmedLeft (22).withTrimmedBottom (6);
    auto top = r.removeFromTop (24);
    name.setBounds (top);

    r.removeFromTop (6);
    auto row = r.removeFromTop (24);
    const int bw = 30;

    for (auto* b : { &armButton, &monButton, &muteButton, &soloButton })
    {
        b->setBounds (row.removeFromLeft (bw));
        row.removeFromLeft (4);
    }

    r.removeFromTop (6);
    inputButton.setBounds (r.removeFromTop (22).withWidth (juce::jmin (r.getWidth(), 170)));
}

void TrackHeader::mouseDown (const juce::MouseEvent& e)
{
    arrange.selectTrack (&track);

    if (e.mods.isPopupMenu())
        showTrackMenu();
    else if (e.getNumberOfClicks() == 2)
        name.showEditor();
}

void TrackHeader::showInputMenu()
{
    auto& edit = track.edit;
    edit.getTransport().ensureContextAllocated();

    juce::PopupMenu m;
    m.addSectionHeader (juce::String::fromUTF8 ("Eingang für ") + track.getName());

    auto current = getInputFor (track);

    for (auto in : edit.getAllInputDevices())
    {
        if (in->getInputDevice().getDeviceType() != te::InputDevice::waveDevice)
            continue;

        auto label = in->getInputDevice().getAliasOrName();
        auto targets = te::getTargetTracks (*in);

        if (! targets.isEmpty() && ! targets.contains (&track))
            label << "   (auf " << targets.getFirst()->getName() << ")";

        te::AudioTrack::Ptr t (&track);
        m.addItem (label, true, in == current, [in, t]
        {
            // Eingang nur dieser Spur zuweisen
            [[maybe_unused]] auto res = in->setTarget (t->itemID, true, &t->edit.getUndoManager(), 0);
            in->setRecordingEnabled (t->itemID, true);
        });
    }

    if (current != nullptr)
    {
        m.addSeparator();
        te::AudioTrack::Ptr t (&track);
        m.addItem ("Kein Eingang", [current, t] { [[maybe_unused]] auto r = current->removeTarget (t->itemID, &t->edit.getUndoManager()); });
    }

    if (m.getNumItems() <= 1)
        m.addItem (juce::String::fromUTF8 ("Keine Audio-Eingänge gefunden – Audio-Einstellungen prüfen"), false, false, [] {});

    auto safe = juce::Component::SafePointer<TrackHeader> (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (inputButton), [safe] (int)
    {
        if (safe != nullptr)
            safe->refresh();
    });
}

void TrackHeader::showTrackMenu()
{
    juce::PopupMenu m;
    auto safe = juce::Component::SafePointer<TrackHeader> (this);
    te::AudioTrack::Ptr t (&track);

    m.addItem ("Umbenennen", [safe] { if (safe != nullptr) safe->name.showEditor(); });

    juce::PopupMenu colours;
    for (int i = 0; i < 8; ++i)
    {
        auto col = Theme::trackColour (i);
        colours.addColouredItem (i + 1, juce::String::charToString (0x25cf) + "  Farbe " + juce::String (i + 1), col, true, false, nullptr);
    }
    m.addSubMenu ("Farbe", colours);
    m.addSeparator();
    m.addItem (juce::String::fromUTF8 ("Spur löschen"), [this, t]
    {
        if (arrange.onDeleteTrack)
            arrange.onDeleteTrack (*t);
    });

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, t] (int result)
    {
        if (result >= 1 && result <= 8)
            t->setColour (Theme::trackColour (result - 1));

        if (safe != nullptr)
            safe->repaint();
    });
}

//==============================================================================
TrackLane::TrackLane (ArrangeView& a, te::AudioTrack& t)
    : track (t), arrange (a)
{
    rebuildClips();
}

void TrackLane::rebuildClips()
{
    clips.clear();

    // stumme (alte) Takes zuerst, damit aktive Takes oben liegen
    auto all = track.getClips();
    std::stable_sort (all.begin(), all.end(), [] (te::Clip* a, te::Clip* b) { return a->isMuted() && ! b->isMuted(); });

    for (auto c : all)
        addAndMakeVisible (clips.add (new ClipComponent (arrange, c)));

    updateRecordingClip();
    resized();
}

void TrackLane::updateRecordingClip()
{
    bool needed = false;

    if (track.edit.getTransport().isRecording())
        for (auto in : track.edit.getAllInputDevices())
            if (in->isRecordingActive() && in->getTargets().contains (track.itemID))
                needed = true;

    if (needed && recordingClip == nullptr)
    {
        recordingClip = std::make_unique<RecordingClipComponent> (arrange, track);
        addAndMakeVisible (*recordingClip);
    }
    else if (! needed)
    {
        recordingClip = nullptr;
    }
}

void TrackLane::resized()
{
    for (auto c : clips)
    {
        auto pos = c->clip->getPosition();
        auto x1 = (int) std::floor (arrange.view.timeToX (pos.getStart()));
        auto x2 = (int) std::ceil (arrange.view.timeToX (pos.getEnd()));

        // nur sinnvolle Größen (sehr lange Regionen beschneiden)
        x1 = juce::jmax (x1, -2000);
        x2 = juce::jmin (x2, getWidth() + 2000);
        c->setBounds (x1, 2, juce::jmax (4, x2 - x1), getHeight() - 4);
        c->setVisible (x2 > 0 && x1 < getWidth());
    }
}

void TrackLane::paint (juce::Graphics& g)
{
    const bool selected = arrange.getSelectedTrack() == &track;
    g.fillAll (selected ? Theme::panel.brighter (0.03f) : Theme::panel);
    drawGrid (g, arrange, getLocalBounds(), false);
    g.setColour (Theme::line);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
}

void TrackLane::mouseDown (const juce::MouseEvent& e)
{
    arrange.selection.deselectAll();
    arrange.selectTrack (&track);

    if (! e.mods.isPopupMenu())
    {
        auto t = arrange.view.xToTime ((float) e.x);
        arrange.edit.getTransport().setPosition (Helpers::snap (arrange.edit, t, arrange.view.snapToGrid && ! e.mods.isAltDown()));
    }
}

void TrackLane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        arrange.zoom (std::pow (1.15, (double) (w.deltaY * 6.0f)), (float) e.x);
        return;
    }

    if (std::abs (w.deltaX) > std::abs (w.deltaY) || e.mods.isShiftDown())
    {
        auto d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        arrange.scrollBy (-(double) d * 400.0 / arrange.view.pixelsPerSecond);
        return;
    }

    Component::mouseWheelMove (e, w);
}

//==============================================================================
TrackRow::TrackRow (ArrangeView& a, te::AudioTrack& t, int index)
    : header (a, t, index), lane (a, t)
{
    addAndMakeVisible (header);
    addAndMakeVisible (lane);
}

void TrackRow::resized()
{
    auto r = getLocalBounds();
    header.setBounds (r.removeFromLeft (230));
    lane.setBounds (r);
}

//==============================================================================
Ruler::Ruler (ArrangeView& a) : arrange (a) {}

void Ruler::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.fillAll (Theme::panel2);

    auto& ts = arrange.edit.tempoSequence;
    auto& transport = arrange.edit.getTransport();

    // Cycle-Bereich (oberer Streifen)
    auto cycleStrip = r.removeFromTop (12);
    g.setColour (Theme::panel3);
    g.fillRect (cycleStrip);

    auto loop = transport.getLoopRange();
    if (loop.getLength() > 0s)
    {
        auto x1 = arrange.view.timeToX (loop.getStart());
        auto x2 = arrange.view.timeToX (loop.getEnd());
        auto c = transport.looping ? juce::Colour (0xfff7c948) : Theme::textDim.withAlpha (0.5f);
        g.setColour (c.withAlpha (transport.looping ? 0.85f : 0.5f));
        g.fillRoundedRectangle (juce::Rectangle<float> (x1, 1.0f, x2 - x1, 10.0f), 3.0f);
    }

    // Takte
    auto t1 = arrange.view.xToTime (0.0f);
    auto t2 = arrange.view.xToTime ((float) getWidth());
    auto beatsPerBar = juce::jmax (1, ts.getTimeSigAt (t1).numerator.get());
    auto barPx = arrange.view.pixelsPerSecond * 60.0 / juce::jmax (1.0, ts.getBpmAt (t1)) * beatsPerBar;
    int barStep = barPx < 18.0 ? 8 : (barPx < 36.0 ? 4 : (barPx < 60.0 ? 2 : 1));

    auto bar1 = juce::jmax (0, (int) std::floor (ts.toBarsAndBeats (t1).getTotalBars()));
    auto bar2 = (int) std::ceil (ts.toBarsAndBeats (t2).getTotalBars()) + 1;

    g.setFont (Theme::font (11.0f, true));

    for (int b = bar1; b <= bar2; ++b)
    {
        auto x = arrange.view.timeToX (ts.toTime (te::tempo::BarsAndBeats { b }));

        if (b % barStep == 0)
        {
            g.setColour (Theme::textDim);
            g.drawVerticalLine ((int) x, (float) r.getY(), (float) r.getBottom());
            g.setColour (Theme::text.withAlpha (0.85f));
            g.drawText (juce::String (b + 1), (int) x + 4, r.getY(), 40, r.getHeight(), juce::Justification::centredLeft);
        }
        else if (barPx > 20)
        {
            g.setColour (Theme::line);
            g.drawVerticalLine ((int) x, (float) r.getBottom() - 5.0f, (float) r.getBottom());
        }
    }

    g.setColour (Theme::line);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
}

void Ruler::mouseDown (const juce::MouseEvent& e)
{
    auto& transport = arrange.edit.getTransport();
    auto t = Helpers::snap (arrange.edit, arrange.view.xToTime ((float) e.x), ! e.mods.isAltDown());

    if (e.y < 12)
    {
        // Cycle-Streifen: ziehen = neuen Bereich, Klick = Cycle an/aus
        draggingCycle = true;
        cycleAnchor = t;
        return;
    }

    draggingCycle = false;
    transport.setUserDragging (true);
    transport.setPosition (t);
}

void Ruler::mouseDrag (const juce::MouseEvent& e)
{
    auto& transport = arrange.edit.getTransport();
    auto t = Helpers::snap (arrange.edit, arrange.view.xToTime ((float) e.x), ! e.mods.isAltDown());

    if (draggingCycle)
    {
        if (e.getDistanceFromDragStart() > 3)
        {
            transport.setLoopRange ({ juce::jmin (cycleAnchor, t), juce::jmax (cycleAnchor, t) });
            transport.looping = true;
            arrange.repaint();
        }
        return;
    }

    transport.setPosition (t);
}

void Ruler::mouseUp (const juce::MouseEvent& e)
{
    auto& transport = arrange.edit.getTransport();

    if (draggingCycle && ! e.mouseWasDraggedSinceMouseDown())
        transport.looping = ! transport.looping.get();

    draggingCycle = false;
    transport.setUserDragging (false);
    arrange.repaint();
}

void Ruler::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    arrange.zoom (std::pow (1.15, (double) (w.deltaY * 6.0f)), (float) e.x);
}

//==============================================================================
PlayheadOverlay::PlayheadOverlay (ArrangeView& a) : arrange (a)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (40);
}

void PlayheadOverlay::timerCallback()
{
    auto x = arrange.view.timeToX (arrange.edit.getTransport().getPosition());

    if (std::abs (x - lastX) > 0.5f)
    {
        auto old = lastX;
        lastX = x;
        repaint ((int) old - 3, 0, 6, getHeight());
        repaint ((int) x - 3, 0, 6, getHeight());
    }

    if (arrange.edit.getTransport().isPlaying())
        arrange.ensurePlayheadVisible();
}

void PlayheadOverlay::paint (juce::Graphics& g)
{
    auto x = arrange.view.timeToX (arrange.edit.getTransport().getPosition());

    if (x < 0 || x > getWidth())
        return;

    auto c = arrange.edit.getTransport().isRecording() ? Theme::rec : juce::Colours::white;
    g.setColour (c.withAlpha (0.9f));
    g.fillRect (juce::Rectangle<float> (x - 0.5f, 0.0f, 1.5f, (float) getHeight()));

    juce::Path tri;
    tri.addTriangle (x - 6.0f, 0.0f, x + 6.0f, 0.0f, x, 8.0f);
    g.fillPath (tri);
}

//==============================================================================
ArrangeView::ArrangeView (te::Edit& e, ViewState& v, te::SelectionManager& s)
    : edit (e), view (v), selection (s)
{
    addAndMakeVisible (ruler);
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&rowsHolder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (playhead);
    addAndMakeVisible (hScroll);
    hScroll.addListener (this);
    hScroll.setAutoHide (false);

    addAndMakeVisible (addTrackButton);
    addTrackButton.setWantsKeyboardFocus (false);
    addTrackButton.setMouseClickGrabsKeyboardFocus (false);
    addTrackButton.onClick = [this] { if (onAddTrack) onAddTrack(); };

    edit.state.addListener (this);
    edit.getTransport().addChangeListener (this);
    selection.addChangeListener (this);

    rebuild();
}

ArrangeView::~ArrangeView()
{
    selection.removeChangeListener (this);
    edit.getTransport().removeChangeListener (this);
    edit.state.removeListener (this);
}

void ArrangeView::valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id)
{
    // Positionsänderungen der Regionen -> nur neu anordnen
    if (v.hasType (te::IDs::AUDIOCLIP) || v.hasType (te::IDs::TRACK) || v.hasType (te::IDs::TAKES)
        || v.hasType (te::IDs::TAKE) || id == te::IDs::bpm || v.hasType (te::IDs::TEMPO) || v.hasType (te::IDs::INPUTDEVICE)
        || v.hasType (te::IDs::INPUTDEVICEDESTINATION))
    {
        if (id == te::IDs::mute && v.hasType (te::IDs::AUDIOCLIP))
            needsRebuild = true;   // Reihenfolge der Takes ändert sich

        triggerAsyncUpdate();
    }
}

void ArrangeView::handleAsyncUpdate()
{
    if (needsRebuild)
    {
        needsRebuild = false;
        rebuild();
        return;
    }

    for (auto r : rows)
    {
        r->header.refresh();
        r->lane.resized();
        for (auto c : r->lane.clips)
            c->updateThumbnail();
        r->lane.repaint();
    }

    ruler.repaint();
}

void ArrangeView::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &edit.getTransport())
    {
        for (auto r : rows)
        {
            r->lane.updateRecordingClip();
            r->header.refresh();
        }

        ruler.repaint();
    }
    else
    {
        repaint();
        for (auto r : rows)
            r->repaint();
    }
}

void ArrangeView::rebuild()
{
    auto scrollY = viewport.getViewPositionY();
    rows.clear();

    int i = 0;
    for (auto t : te::getAudioTracks (edit))
    {
        auto row = rows.add (new TrackRow (*this, *t, i++));
        rowsHolder.addAndMakeVisible (row);
    }

    layoutRows();
    viewport.setViewPosition (0, scrollY);
    viewChanged();
}

void ArrangeView::layoutRows()
{
    auto w = viewport.getMaximumVisibleWidth();
    int y = 0;

    for (auto r : rows)
    {
        r->setBounds (0, y, w, view.trackHeight);
        y += view.trackHeight;
    }

    addTrackButton.setBounds (0, 0, 0, 0);
    rowsHolder.setSize (w, juce::jmax (y + 60, viewport.getHeight()));

    // "+ Spur"-Knopf unter die letzte Spur
    addTrackButton.setBounds (viewport.getX() + 12, viewport.getY() + y - viewport.getViewPositionY() + 12, 110, 28);
    addTrackButton.setVisible (addTrackButton.getBottom() < viewport.getBottom());
}

void ArrangeView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);

    // Platzhalter über den Spurköpfen
    g.setColour (Theme::panel2);
    g.fillRect (0, 0, getHeaderWidth(), 30);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.0f, true));
    g.drawText ("SPUREN", 12, 0, getHeaderWidth() - 12, 30, juce::Justification::centredLeft);
    g.setColour (Theme::line);
    g.drawHorizontalLine (29, 0.0f, (float) getHeaderWidth());
    g.drawVerticalLine (getHeaderWidth() - 1, 0.0f, 30.0f);

    if (rows.isEmpty())
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (16.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Zieh deinen Beat (WAV/MP3) hier rein\noder klick oben auf „Beat laden“."),
                          getLocalBounds().withTrimmedLeft (getHeaderWidth()).withTrimmedTop (30), juce::Justification::centred, 2);
    }
}

void ArrangeView::paintOverChildren (juce::Graphics& g)
{
    if (! dropHighlight.isEmpty())
    {
        g.setColour (Theme::accent.withAlpha (0.18f));
        g.fillRect (dropHighlight);
        g.setColour (Theme::accent);
        g.drawRect (dropHighlight, 2);
    }
}

void ArrangeView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (30);
    ruler.setBounds (top.withTrimmedLeft (getHeaderWidth()));

    auto bottom = r.removeFromBottom (12);
    hScroll.setBounds (bottom.withTrimmedLeft (getHeaderWidth()).withTrimmedRight (10));

    viewport.setBounds (r);
    layoutRows();

    playhead.setBounds (getLocalBounds().withTrimmedLeft (getHeaderWidth()).withTrimmedBottom (12).withTrimmedRight (10).withTrimmedTop (12));
    viewChanged();
}

void ArrangeView::viewChanged()
{
    // Horizontale Scrollbar anpassen
    auto end = juce::jmax (Helpers::getEndOfContent (edit).inSeconds() + 30.0,
                           edit.getTransport().getPosition().inSeconds() + 10.0, 120.0);
    auto visible = getLaneAreaWidth() / view.pixelsPerSecond;

    updatingScrollbar = true;
    hScroll.setRangeLimits (0.0, juce::jmax (end, view.scrollSeconds + visible));
    hScroll.setCurrentRange (view.scrollSeconds, visible);
    updatingScrollbar = false;

    for (auto r : rows)
    {
        r->lane.resized();
        r->lane.repaint();
    }

    ruler.repaint();
    playhead.repaint();
    layoutRows();
    view.changed();
}

void ArrangeView::scrollBarMoved (juce::ScrollBar*, double newStart)
{
    if (updatingScrollbar)
        return;

    view.scrollSeconds = juce::jmax (0.0, newStart);
    viewChanged();
}

void ArrangeView::zoom (double factor, float anchorX)
{
    auto anchorTime = view.xToTime (anchorX).inSeconds();
    view.pixelsPerSecond = juce::jlimit (2.0, 800.0, view.pixelsPerSecond * factor);
    view.scrollSeconds = juce::jmax (0.0, anchorTime - anchorX / view.pixelsPerSecond);
    viewChanged();
}

void ArrangeView::scrollBy (double seconds)
{
    view.scrollSeconds = juce::jmax (0.0, view.scrollSeconds + seconds);
    viewChanged();
}

void ArrangeView::ensurePlayheadVisible()
{
    auto x = view.timeToX (edit.getTransport().getPosition());
    auto w = (float) getLaneAreaWidth();

    if (x > w - 20.0f || x < 0.0f)
    {
        view.scrollSeconds = juce::jmax (0.0, edit.getTransport().getPosition().inSeconds() - (w * 0.1) / view.pixelsPerSecond);
        viewChanged();
    }
}

te::AudioTrack* ArrangeView::getSelectedTrack() const
{
    for (int i = 0; i < selection.getNumObjectsSelected(); ++i)
        if (auto t = dynamic_cast<te::AudioTrack*> (selection.getSelectedObject (i)))
            return t;

    if (auto t = dynamic_cast<te::AudioTrack*> (selectedTrackFallback.get()))
        if (te::getAudioTracks (edit).contains (t))
            return t;

    return nullptr;
}

void ArrangeView::selectTrack (te::AudioTrack* t)
{
    selectedTrackFallback = t;

    for (auto r : rows)
    {
        r->header.repaint();
        r->lane.repaint();
    }

    view.changed();
}

//==============================================================================
bool ArrangeView::isInterestedInFileDrag (const juce::StringArray& files)
{
    auto& fm = edit.engine.getAudioFileFormatManager().readFormatManager;

    for (auto& f : files)
        if (fm.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr)
            return true;

    return false;
}

void ArrangeView::fileDragMove (const juce::StringArray&, int x, int y)
{
    juce::ignoreUnused (x);
    dropHighlight = {};

    for (auto r : rows)
    {
        auto b = getLocalArea (r, r->getLocalBounds());
        if (b.contains (getHeaderWidth() + 1, y))
            dropHighlight = b.withTrimmedLeft (getHeaderWidth());
    }

    if (dropHighlight.isEmpty())
        dropHighlight = viewport.getBounds().withTrimmedLeft (getHeaderWidth());

    repaint();
}

void ArrangeView::fileDragExit (const juce::StringArray&)
{
    dropHighlight = {};
    repaint();
}

void ArrangeView::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropHighlight = {};
    repaint();

    te::AudioTrack* target = nullptr;

    for (auto r : rows)
        if (getLocalArea (r, r->getLocalBounds()).contains (getHeaderWidth() + 1, y))
            target = &r->header.track;

    auto time = x > getHeaderWidth() ? Helpers::snap (edit, view.xToTime ((float) (x - getHeaderWidth())), view.snapToGrid)
                                     : te::TimePosition();

    if (onImportFile)
        for (auto& f : files)
            onImportFile (juce::File (f), target, time);
}
