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
    const float radius = 6.0f;

    auto col = muted ? Theme::textFaint : trackCol;

    // Körper: Farbverlauf in Spurfarbe
    {
        juce::ColourGradient grad (col.withAlpha (muted ? 0.10f : 0.34f).overlaidWith (Theme::panel.withAlpha (0.25f)), 0, r.getY(),
                                   col.withAlpha (muted ? 0.06f : 0.20f), 0, r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, radius);
    }

    // Kopfzeile
    auto header = r.withHeight (17.0f);
    {
        juce::Path p;
        p.addRoundedRectangle (header.getX(), header.getY(), header.getWidth(), header.getHeight(), radius, radius, true, true, false, false);
        juce::ColourGradient hg (col.brighter (0.15f).withAlpha (muted ? 0.3f : 0.95f), 0, header.getY(),
                                 col.withAlpha (muted ? 0.25f : 0.85f), 0, header.getBottom(), false);
        g.setGradientFill (hg);
        g.fillPath (p);
    }

    g.setColour (muted ? Theme::textDim : juce::Colours::black.withAlpha (0.82f));
    g.setFont (Theme::font (11.5f, Theme::Weight::semibold));
    auto title = clip->getName();
    if (muted) title << juce::String::fromUTF8 ("  · stumm");

    auto titleArea = header.reduced (7.0f, 0);

    // Takes-Hinweis
    if (auto n = countOverlappingTakes(); n > 0 && getWidth() > 90)
    {
        auto badge = titleArea.removeFromRight (58.0f).reduced (0, 2.5f);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRoundedRectangle (badge, 5.0f);
        g.setColour (juce::Colours::white);
        g.setFont (Theme::font (10.0f, Theme::Weight::semibold));
        g.drawText (juce::String (n + 1) + " Takes", badge, juce::Justification::centred);
        g.setFont (Theme::font (11.5f, Theme::Weight::semibold));
        g.setColour (muted ? Theme::textDim : juce::Colours::black.withAlpha (0.82f));
    }

    g.drawText (title, titleArea.toNearestInt(), juce::Justification::centredLeft, true);

    // Wellenform
    if (thumbnail != nullptr)
    {
        if (auto acb = dynamic_cast<te::AudioClipBase*> (clip.get()))
        {
            auto area = getLocalBounds().withTrimmedTop (19).reduced (0, 3);
            auto pos = clip->getPosition();
            auto speed = acb->getSpeedRatio();

            auto visLeft = juce::jmax (0, -getX());
            auto visRight = juce::jmin (getWidth(), (getParentWidth() > 0 ? getParentWidth() : getWidth()) - getX());

            if (visRight > visLeft)
            {
                auto tStart = arrange.view.xToTime ((float) (getX() + visLeft));
                auto tEnd = arrange.view.xToTime ((float) (getX() + visRight));
                auto srcStart = ((tStart - pos.getStart()) + pos.getOffset()) * speed;
                auto srcEnd = ((tEnd - pos.getStart()) + pos.getOffset()) * speed;

                auto drawArea = area.withX (visLeft).withWidth (visRight - visLeft);

                // Mittellinie
                g.setColour (col.withAlpha (0.25f));
                g.drawHorizontalLine (drawArea.getCentreY(), (float) drawArea.getX(), (float) drawArea.getRight());

                if (thumbnail->isGeneratingProxy())
                {
                    g.setColour (Theme::textDim);
                    g.setFont (Theme::font (11.0f));
                    g.drawText (juce::String::fromUTF8 ("Wellenform wird berechnet…"), drawArea, juce::Justification::centred);
                }
                else
                {
                    auto gain = juce::Decibels::decibelsToGain (acb->getGainDB());
                    g.setColour ((muted ? Theme::textDim : col.brighter (0.55f)).withAlpha (muted ? 0.35f : 0.95f));
                    thumbnail->drawChannels (g, drawArea,
                                             te::TimeRange (te::TimePosition::fromSeconds (srcStart.inSeconds()),
                                                            te::TimePosition::fromSeconds (srcEnd.inSeconds())),
                                             (float) gain);
                }
            }

            // Fades
            auto fadeIn = acb->getFadeIn().inSeconds() * arrange.view.pixelsPerSecond;
            auto fadeOut = acb->getFadeOut().inSeconds() * arrange.view.pixelsPerSecond;
            auto fr = r.withTrimmedTop (17.0f);

            g.setColour (juce::Colours::black.withAlpha (0.38f));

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

            // Fade-Griffe (nur bei Maus oder Auswahl)
            if (isMouseOver() || selected)
            {
                g.setColour (juce::Colours::white.withAlpha (0.85f));
                g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ fr.getX() + (float) fadeIn + 4.0f, fr.getY() + 4.0f }));
                g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ fr.getRight() - (float) fadeOut - 4.0f, fr.getY() + 4.0f }));
            }
        }
    }

    g.setColour (selected ? juce::Colours::white.withAlpha (0.95f) : col.withAlpha (0.65f));
    g.drawRoundedRectangle (r, radius, selected ? 1.6f : 1.0f);
}

ClipComponent::DragMode ClipComponent::getModeFor (juce::Point<int> p) const
{
    const int edge = juce::jmin (8, getWidth() / 4);

    if (p.y >= 17 && p.y < 31)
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
    repaint();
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
    juce::ColourGradient grad (Theme::rec.withAlpha (0.32f), 0, r.getY(), Theme::rec.withAlpha (0.16f), 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 6.0f);

    juce::Path p;
    auto header = r.withHeight (17.0f);
    p.addRoundedRectangle (header.getX(), header.getY(), header.getWidth(), header.getHeight(), 6.0f, 6.0f, true, true, false, false);
    g.setColour (Theme::rec);
    g.fillPath (p);

    g.setColour (juce::Colours::white);
    g.setFont (Theme::font (11.5f, Theme::Weight::semibold));
    g.drawText (juce::String::fromUTF8 ("●  Aufnahme"), header.reduced (7.0f, 0).toNearestInt(), juce::Justification::centredLeft, true);
    g.setColour (Theme::rec.brighter (0.3f));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);

    if (thumbnail != nullptr && thumbnail->thumb != nullptr)
    {
        auto len = thumbnail->thumb->getTotalLength();
        auto shown = getWidth() / arrange.view.pixelsPerSecond;
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        thumbnail->thumb->drawChannels (g, getLocalBounds().withTrimmedTop (19).reduced (0, 3),
                                        juce::jmax (0.0, len - shown), len, 1.0f);
    }
}

//==============================================================================
TrackHeader::TrackHeader (ArrangeView& a, te::AudioTrack& t, int i)
    : track (t), arrange (a), index (i)
{
    name.setText (track.getName(), juce::dontSendNotification);
    name.setFont (Theme::font (14.0f, Theme::Weight::semibold));
    name.setMinimumHorizontalScale (0.8f);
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

    armButton.setGlowWhenOn (true);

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
    inputButton.setLabel (in != nullptr ? in->getInputDevice().getAliasOrName() : juce::String ("Kein Eingang"));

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
    repaint (getWidth() - 14, 0, 8, getHeight());
}

void TrackHeader::paint (juce::Graphics& g)
{
    const bool selected = arrange.getSelectedTrack() == &track;
    auto r = getLocalBounds().toFloat();

    g.setColour (selected ? Theme::panel3.withAlpha (0.9f) : Theme::panel2);
    g.fillRect (r);

    if (selected)
    {
        juce::ColourGradient grad (track.getColour().withAlpha (0.16f), 0, 0, track.getColour().withAlpha (0.0f), r.getWidth() * 0.7f, 0, false);
        g.setGradientFill (grad);
        g.fillRect (r);
    }

    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
    g.setColour (juce::Colours::white.withAlpha (0.03f));
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.setColour (Theme::line);
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());

    // Farbstreifen
    g.setColour (track.getColour());
    g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, 8.0f, 4.0f, r.getHeight() - 16.0f), 2.0f);

    // Nummer
    g.setColour (Theme::textFaint);
    g.setFont (Theme::mono (11.0f));
    g.drawText (juce::String (index + 1).paddedLeft ('0', 2), juce::Rectangle<int> (16, 9, 20, 22), juce::Justification::centredLeft);

    // vertikale Pegelanzeige rechts
    auto meter = juce::Rectangle<float> (r.getRight() - 12.0f, 10.0f, 4.0f, r.getHeight() - 20.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (meter, 2.0f);
    auto lvl = meter.withTop (meter.getBottom() - meter.getHeight() * inputLevel);
    juce::ColourGradient mg (Theme::rec, 0, meter.getY(), Theme::play, 0, meter.getBottom(), false);
    mg.addColour (0.3, Theme::cycle);
    g.setGradientFill (mg);
    g.fillRoundedRectangle (lvl, 2.0f);
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (0, 8).withTrimmedLeft (40).withTrimmedRight (22);
    name.setBounds (r.removeFromTop (22).translated (-4, 0));

    r.removeFromTop (5);
    auto row = r.removeFromTop (24);

    for (auto* b : { &armButton, &monButton, &muteButton, &soloButton })
    {
        b->setBounds (row.removeFromLeft (24));
        row.removeFromLeft (5);
    }

    r.removeFromTop (5);
    inputButton.setBounds (r.removeFromTop (22).withWidth (juce::jmin (r.getWidth() + 6, 168)).translated (-8, 0));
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
    g.fillAll (selected ? juce::Colour (0xff1a1b21) : Theme::panel);
    drawGrid (g, arrange, getLocalBounds(), false);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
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
    juce::ColourGradient bg (Theme::panel2.brighter (0.03f), 0, 0, Theme::panel2, 0, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillRect (r);

    auto& ts = arrange.edit.tempoSequence;
    auto& transport = arrange.edit.getTransport();

    // Cycle-Streifen oben
    auto cycleStrip = r.removeFromTop (12);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (cycleStrip);

    auto loop = transport.getLoopRange();
    if (loop.getLength() > 0s)
    {
        auto x1 = arrange.view.timeToX (loop.getStart());
        auto x2 = arrange.view.timeToX (loop.getEnd());
        auto bar = juce::Rectangle<float> (x1, 1.5f, x2 - x1, 9.0f);

        if (transport.looping)
        {
            juce::ColourGradient cg (Theme::cycle.brighter (0.2f), 0, bar.getY(), Theme::cycle.darker (0.15f), 0, bar.getBottom(), false);
            g.setGradientFill (cg);
        }
        else
        {
            g.setColour (Theme::textFaint.withAlpha (0.6f));
        }

        g.fillRoundedRectangle (bar, 4.5f);

        // Cycle-Bereich dezent in den Spuren andeuten
        if (transport.looping)
        {
            g.setColour (Theme::cycle.withAlpha (0.06f));
            g.fillRect (juce::Rectangle<float> (x1, 12.0f, x2 - x1, (float) getHeight() - 12.0f));
        }
    }

    auto t1 = arrange.view.xToTime (0.0f);
    auto t2 = arrange.view.xToTime ((float) getWidth());
    auto beatsPerBar = juce::jmax (1, ts.getTimeSigAt (t1).numerator.get());
    auto barPx = arrange.view.pixelsPerSecond * 60.0 / juce::jmax (1.0, ts.getBpmAt (t1)) * beatsPerBar;
    int barStep = barPx < 18.0 ? 8 : (barPx < 36.0 ? 4 : (barPx < 60.0 ? 2 : 1));

    auto bar1 = juce::jmax (0, (int) std::floor (ts.toBarsAndBeats (t1).getTotalBars()));
    auto bar2 = (int) std::ceil (ts.toBarsAndBeats (t2).getTotalBars()) + 1;

    g.setFont (Theme::font (11.0f, Theme::Weight::semibold));

    for (int b = bar1; b <= bar2; ++b)
    {
        auto x = arrange.view.timeToX (ts.toTime (te::tempo::BarsAndBeats { b }));

        if (b % barStep == 0)
        {
            g.setColour (Theme::textFaint);
            g.drawVerticalLine ((int) x, (float) r.getY() + 3.0f, (float) r.getBottom());
            g.setColour (Theme::text.withAlpha (0.8f));
            g.drawText (juce::String (b + 1), (int) x + 5, r.getY(), 40, r.getHeight(), juce::Justification::centredLeft);
        }

        // Schläge
        if (barPx > 60)
        {
            for (int beat = 1; beat < beatsPerBar; ++beat)
            {
                auto bx = arrange.view.timeToX (ts.toTime (te::tempo::BarsAndBeats { b, te::BeatDuration::fromBeats (beat) }));
                g.setColour (Theme::line.brighter (0.2f));
                g.drawVerticalLine ((int) bx, (float) r.getBottom() - 5.0f, (float) r.getBottom());
            }
        }
    }

    g.setColour (juce::Colours::black.withAlpha (0.6f));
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

    if (x < -6 || x > getWidth() + 6)
        return;

    auto c = arrange.edit.getTransport().isRecording() ? Theme::rec : juce::Colours::white;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (x + 0.5f, 0.0f, 2.0f, (float) getHeight()));
    g.setColour (c.withAlpha (0.95f));
    g.fillRect (juce::Rectangle<float> (x - 0.5f, 0.0f, 1.5f, (float) getHeight()));

    juce::Path tri;
    tri.startNewSubPath (x - 6.0f, 0.0f);
    tri.lineTo (x + 6.5f, 0.0f);
    tri.lineTo (x + 6.5f, 5.0f);
    tri.lineTo (x + 0.25f, 11.0f);
    tri.lineTo (x - 6.0f, 5.0f);
    tri.closeSubPath();
    g.fillPath (tri.createPathWithRoundedCorners (2.0f));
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
    addTrackButton.setTooltip ("Neue Spur (Cmd+T)");
    addAndMakeVisible (emptyImportButton);
    emptyImportButton.onClick = [this] { if (onImportRequested) onImportRequested(); };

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

    rowsHolder.setSize (w, juce::jmax (y + 60, viewport.getHeight()));

    // "+ Spur" oben in der Ecke über den Spurköpfen
    addTrackButton.setBounds (getHeaderWidth() - 86, 4, 78, 22);

    const bool empty = Helpers::getEndOfContent (edit) <= te::TimePosition();
    auto emptyArea = viewport.getBounds().withTrimmedLeft (getHeaderWidth()).withTrimmedBottom (60);
    emptyImportButton.setVisible (empty && emptyArea.getHeight() > 240);
    emptyImportButton.setBounds (emptyArea.getCentreX() - 75, emptyArea.getCentreY() + 105 - 52, 150, 34);
}

void ArrangeView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);

    // Kopf über den Spurköpfen
    auto corner = juce::Rectangle<int> (0, 0, getHeaderWidth(), 30);
    g.setColour (Theme::panel2.brighter (0.02f));
    g.fillRect (corner);
    Theme::drawCaps (g, juce::String (rows.size()) + (rows.size() == 1 ? " Spur" : " Spuren"), corner.withTrimmedLeft (16).withTrimmedRight (90),
                     juce::Justification::centredLeft, 9.5f, Theme::textDim);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine (29, 0.0f, (float) getHeaderWidth());
    g.setColour (Theme::line);
    g.drawVerticalLine (getHeaderWidth() - 1, 0.0f, 30.0f);

    // Spalte unter den Spurköpfen
    g.setColour (Theme::panel2);
    g.fillRect (0, 30, getHeaderWidth(), getHeight() - 30);
}

void ArrangeView::paintEmptyState (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto card = area.withSizeKeepingCentre (juce::jmin (440, area.getWidth() - 40), 210).toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (card.translated (0, 6), 18.0f);
    Theme::drawPanel (g, card, 18.0f, Theme::panel2);

    // gestrichelter Rand als Drop-Zone
    juce::Path border;
    border.addRoundedRectangle (card.reduced (10.0f), 12.0f);
    juce::Path dashed;
    const float dashes[] = { 6.0f, 5.0f };
    juce::PathStrokeType (1.2f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (Theme::accent.withAlpha (0.35f));
    g.fillPath (dashed);

    auto inner = card.reduced (24.0f, 22.0f);
    auto iconArea = inner.removeFromTop (54.0f).withSizeKeepingCentre (54.0f, 54.0f);
    juce::ColourGradient ig (Theme::accent.withAlpha (0.3f), iconArea.getX(), iconArea.getY(), Theme::accent2.withAlpha (0.15f), iconArea.getRight(), iconArea.getBottom(), false);
    g.setGradientFill (ig);
    g.fillEllipse (iconArea);
    Icons::draw (g, Icons::Type::waveform, iconArea.reduced (13.0f), Theme::accent, 2.0f);

    inner.removeFromTop (12.0f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (17.0f, Theme::Weight::bold));
    g.drawText ("Zieh deinen Beat hier rein", inner.removeFromTop (24.0f), juce::Justification::centred);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (13.0f));
    g.drawText (juce::String::fromUTF8 ("WAV, AIFF oder MP3 – BPM wird aus dem Dateinamen erkannt"), inner.removeFromTop (20.0f), juce::Justification::centred);
}

void ArrangeView::paintOverChildren (juce::Graphics& g)
{
    if (Helpers::getEndOfContent (edit) <= te::TimePosition() && ! edit.getTransport().isRecording())
    {
        auto area = viewport.getBounds().withTrimmedLeft (getHeaderWidth());
        if (area.getHeight() > 240)
            paintEmptyState (g, area.withTrimmedBottom (60));
    }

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
