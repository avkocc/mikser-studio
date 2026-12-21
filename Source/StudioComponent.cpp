#include "StudioComponent.h"

//==============================================================================
TransportDisplay::TransportDisplay (te::Edit& e) : edit (e)
{
    bpmLabel.setEditable (false, true, false);
    bpmLabel.setJustificationType (juce::Justification::centred);
    bpmLabel.setFont (Theme::mono (16.0f));
    bpmLabel.setColour (juce::Label::textWhenEditingColourId, Theme::text);
    bpmLabel.setColour (juce::Label::backgroundWhenEditingColourId, Theme::panel3);
    bpmLabel.setColour (juce::Label::textColourId, Theme::accent);
    bpmLabel.setTooltip ("Doppelklick: Tempo eingeben");
    bpmLabel.onTextChange = [this]
    {
        auto v = bpmLabel.getText().retainCharacters ("0123456789.,").replaceCharacter (',', '.').getDoubleValue();

        if (v >= 30.0 && v <= 300.0 && onBpmChanged)
            onBpmChanged (v);

        refreshBpm();
    };
    addAndMakeVisible (bpmLabel);
    refreshBpm();
    startTimerHz (25);
}

void TransportDisplay::refreshBpm()
{
    if (! bpmLabel.isBeingEdited())
    {
        auto bpm = edit.tempoSequence.getTempo (0)->getBpm();
        auto text = std::abs (bpm - std::round (bpm)) < 0.01 ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 2);

        if (bpmLabel.getText() != text)
            bpmLabel.setText (text, juce::dontSendNotification);
    }
}

void TransportDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    // dunkles Glas-Display
    juce::ColourGradient grad (juce::Colour (0xff0a0b0e), 0, r.getY(), juce::Colour (0xff121319), 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX() + 10, r.getRight() - 10);

    auto& transport = edit.getTransport();
    auto pos = transport.getPosition();
    auto& sig = edit.tempoSequence.getTimeSigAt (pos);

    auto fields = getFieldAreas();

    auto drawField = [&g] (juce::Rectangle<int> a, const juce::String& big, const juce::String& small, juce::Colour c, float size)
    {
        g.setColour (c);
        g.setFont (Theme::mono (size));
        g.drawText (big, a.withTrimmedBottom (13).translated (0, 2), juce::Justification::centred);
        Theme::drawCaps (g, small, a.removeFromBottom (14), juce::Justification::centred, 8.5f, Theme::textFaint);
    };

    auto mainCol = transport.isRecording() ? Theme::rec : (transport.isPlaying() ? Theme::play : Theme::text);
    drawField (fields[0], Helpers::formatBarsBeats (edit, pos), "Takt", mainCol, 22.0f);
    drawField (fields[1], Helpers::formatTime (pos.inSeconds()), "Zeit", Theme::text.withAlpha (0.85f), 16.0f);
    drawField (fields[2], {}, "BPM", Theme::accent, 16.0f);
    drawField (fields[3], juce::String (sig.numerator.get()) + "/" + juce::String (sig.denominator.get()), "Taktart", Theme::text.withAlpha (0.85f), 16.0f);

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (int i = 0; i < 3; ++i)
        g.fillRect (juce::Rectangle<float> ((float) fields[(size_t) i].getRight(), r.getY() + 10.0f, 1.0f, r.getHeight() - 20.0f));

    // Aufnahme-Punkt
    if (transport.isRecording())
    {
        auto dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getX() + 12.0f, r.getY() + 12.0f });
        g.setColour (Theme::rec.withAlpha ((juce::Time::getMillisecondCounter() / 500) % 2 ? 1.0f : 0.35f));
        g.fillEllipse (dot);
    }
}

std::array<juce::Rectangle<int>, 4> TransportDisplay::getFieldAreas() const
{
    auto area = getLocalBounds().reduced (10, 4);
    auto total = (float) area.getWidth();
    std::array<juce::Rectangle<int>, 4> f;
    f[0] = area.removeFromLeft ((int) (total * 0.36f));
    f[1] = area.removeFromLeft ((int) (total * 0.26f));
    f[2] = area.removeFromLeft ((int) (total * 0.20f));
    f[3] = area;
    return f;
}

void TransportDisplay::resized()
{
    bpmLabel.setBounds (getFieldAreas()[2].withTrimmedBottom (13).translated (0, 2));
}

void TransportDisplay::mouseDown (const juce::MouseEvent& e)
{
    // Klick auf die Taktart: 4/4 <-> 3/4 <-> 6/8
    if (getFieldAreas()[3].contains (e.getPosition()))
    {
        te::TimeSigSetting::Ptr ts (edit.tempoSequence.getTimeSig (0));
        juce::PopupMenu m;
        for (auto [n, d] : std::initializer_list<std::pair<int, int>> { { 4, 4 }, { 3, 4 }, { 6, 8 }, { 2, 4 } })
            m.addItem (juce::String (n) + "/" + juce::String (d), [ts, n, d] { ts->setStringTimeSig (juce::String (n) + "/" + juce::String (d)); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }
}

//==============================================================================
//==============================================================================
StudioComponent::StudioComponent (te::Engine& e) : engine (e)
{
    setWantsKeyboardFocus (true);

    for (auto* b : std::initializer_list<juce::Component*> { &projectButton, &importButton, &toStartButton, &playButton, &recordButton,
                                                             &cycleButton, &metronomeButton, &countInButton, &snapButton,
                                                             &lowLatencyButton, &inspectorButton, &mixerButton, &exportButton, &statusLabel })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
    }

    recordButton.setIconColourWhenOff (Theme::rec);
    playButton.setIconColourWhenOff (Theme::text);
    toStartButton.setIconColourWhenOff (Theme::text);
    cycleButton.setIconColourWhenOff (Theme::text);
    recordButton.setGlowWhenOn (true);
    lowLatencyButton.setGlowWhenOn (true);
    projectButton.setTooltip (juce::String::fromUTF8 ("Projekt: Neu, Öffnen, Speichern, Export, Einstellungen"));

    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setFont (Theme::font (12.0f));
    statusLabel.setMinimumHorizontalScale (0.7f);

    addAndMakeVisible (divider);
    divider.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    divider.onDrag = [this] (int dy)
    {
        if (dy == 0) mixerHeightAtDragStart = mixerHeight;
        mixerHeight = juce::jlimit (220, juce::jmax (240, getHeight() - 300), mixerHeightAtDragStart - dy);
        resized();
    };
    statusLabel.setColour (juce::Label::textColourId, Theme::textDim);

    projectButton.onClick   = [this] { showProjectMenu(); };
    importButton.onClick    = [this]
    {
        auto fc = std::make_shared<juce::FileChooser> ("Beat oder Audiodatei laden",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       engine.getAudioFileFormatManager().readFormatManager.getWildcardForAllFormats());
        fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this, fc] (const juce::FileChooser&)
                         {
                             if (fc->getResult().existsAsFile())
                                 importAudioFile (fc->getResult(), nullptr, {});
                         });
    };

    toStartButton.onClick   = [this] { if (edit) edit->getTransport().setPosition (0s); };
    playButton.onClick      = [this] { togglePlay(); };
    recordButton.onClick    = [this] { toggleRecord(); };
    cycleButton.onClick     = [this]
    {
        if (! edit) return;
        auto& t = edit->getTransport();

        if (t.getLoopRange().getLength() <= 0s)
        {
            auto start = Helpers::snap (*edit, t.getPosition(), true);
            auto startBar = (int) std::floor (edit->tempoSequence.toBarsAndBeats (start).getTotalBars());
            auto loopStart = edit->tempoSequence.toTime (te::tempo::BarsAndBeats { startBar });
            auto loopEnd = edit->tempoSequence.toTime (te::tempo::BarsAndBeats { startBar + 4 });
            t.setLoopRange (te::TimeRange (loopStart, loopEnd));
        }

        t.looping = ! t.looping.get();
        updateButtons();
        if (arrange) arrange->repaint();
    };

    metronomeButton.onClick = [this] { if (edit) { edit->clickTrackEnabled = ! edit->clickTrackEnabled.get(); updateButtons(); } };
    countInButton.onClick   = [this]
    {
        if (! edit) return;
        edit->setCountInMode (edit->getCountInMode() == te::Edit::CountIn::none ? te::Edit::CountIn::oneBar : te::Edit::CountIn::none);
        updateButtons();
    };
    snapButton.onClick      = [this] { view.snapToGrid = ! view.snapToGrid; updateButtons(); };
    lowLatencyButton.onClick = [this] { setLowLatency (! lowLatencyActive); };
    mixerButton.onClick     = [this] { mixerVisible = ! mixerVisible; getSettings().setValue ("mixerVisible", mixerVisible); updateButtons(); resized(); };
    inspectorButton.onClick = [this] { inspectorVisible = ! inspectorVisible; getSettings().setValue ("inspectorVisible", inspectorVisible); updateButtons(); resized(); };
    inspectorButton.setTooltip ("Inspector ein/aus (I)");
    mixerVisible = getSettings().getBoolValue ("mixerVisible", false);
    inspectorVisible = getSettings().getBoolValue ("inspectorVisible", true);
    exportButton.onClick    = [this] { exportAudio(); };

    toStartButton.setTooltip ("Zum Anfang (Enter)");
    playButton.setTooltip ("Play / Stop (Leertaste)");
    recordButton.setTooltip ("Aufnahme (R)");
    cycleButton.setTooltip (juce::String::fromUTF8 ("Cycle an/aus (C) – Bereich oben im Lineal ziehen"));
    metronomeButton.setTooltip ("Metronom (K)");
    countInButton.setTooltip (juce::String::fromUTF8 ("Einzähler: 1 Takt vor der Aufnahme"));
    snapButton.setTooltip (juce::String::fromUTF8 ("Raster: Regionen einrasten (⌥ beim Ziehen = frei)"));
    lowLatencyButton.setTooltip (juce::String::fromUTF8 ("Low Latency: umgeht beim Einsingen alle Plugins mit Verzögerung, damit du dich ohne Delay hörst"));
    mixerButton.setTooltip ("Mixer ein/aus (X)");

    PluginChooser::onScanRequested() = [this] { showPluginScanner(); };

    engine.getDeviceManager().addChangeListener (this);

    // Letztes Projekt öffnen oder ein neues Startprojekt anlegen
    auto last = juce::File (getSettings().getValue ("lastProject"));

    if (last.existsAsFile())
        openProjectFile (last);
    else
    {
        auto folder = getProjectsFolder().getNonexistentChildFile ("Mein erster Song", {}, false);
        folder.createDirectory();
        auto file = folder.getChildFile (folder.getFileName() + ".mstudio");
        setEdit (te::createEmptyEdit (engine, file), true);
    }

    startTimerHz (10);
    setSize (1440, 900);
    showWelcome();
}

StudioComponent::~StudioComponent()
{
    engine.getDeviceManager().removeChangeListener (this);
    PluginChooser::onScanRequested() = nullptr;
    renderHandle.reset();
    closeProject();
}

juce::File StudioComponent::getProjectsFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Mikser Studio");
    f.createDirectory();
    return f;
}

juce::PropertiesFile& StudioComponent::getSettings()
{
    static std::unique_ptr<juce::PropertiesFile> props;

    if (props == nullptr)
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Mikser Studio";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        o.folderName = "Mikser Studio";
        props = std::make_unique<juce::PropertiesFile> (o);
    }

    return *props;
}

//==============================================================================
void StudioComponent::setEdit (std::unique_ptr<te::Edit> newEdit, bool isNew)
{
    arrange.reset();
    mixer.reset();
    inspector.reset();
    display.reset();
    lowLatencyBypassed.clear();
    lowLatencyActive = false;
    selection.deselectAll();

    if (edit != nullptr)
        edit->getTransport().removeChangeListener (this);

    edit = std::move (newEdit);

    if (edit == nullptr)
        return;

    edit->playInStopEnabled = true;
    edit->getTransport().addChangeListener (this);

    projectRoot = edit->editFileRetriever ? edit->editFileRetriever().getParentDirectory() : juce::File();
    getSettings().setValue ("lastProject", edit->editFileRetriever ? edit->editFileRetriever().getFullPathName() : juce::String());
    if (edit->editFileRetriever)
        addToRecent (edit->editFileRetriever());

    if (isNew)
    {
        edit->ensureNumberOfAudioTracks (2);
        auto tracks = te::getAudioTracks (*edit);
        tracks[0]->setName ("Beat");
        tracks[0]->setColour (Theme::trackColour (0));
        tracks[1]->setName ("Vocal 1");
        tracks[1]->setColour (Theme::trackColour (1));
        edit->tempoSequence.getTempo (0)->setBpm (140.0);
        edit->setCountInMode (te::Edit::CountIn::none);
        edit->getUndoManager().clearUndoHistory();
    }

    setupInputs (isNew);

    view.scrollSeconds = 0.0;
    view.onChanged = [this]
    {
        updateButtons();
        if (inspector != nullptr && arrange != nullptr)
            inspector->setTrack (arrange->getSelectedTrack());
    };

    arrange = std::make_unique<ArrangeView> (*edit, view, selection);
    arrange->onImportFile = [this] (const juce::File& f, te::AudioTrack* t, te::TimePosition pos) { importAudioFile (f, t, pos); };
    arrange->onAddTrack = [this] { addTrack(); };
    arrange->onImportRequested = [this] { importButton.triggerClick(); };
    arrange->onDeleteTrack = [this] (te::AudioTrack& t) { deleteTrack (t); };
    addAndMakeVisible (*arrange);

    mixer = std::make_unique<MixerView> (*edit);
    addAndMakeVisible (*mixer);

    inspector = std::make_unique<InspectorView> (*edit);
    addAndMakeVisible (*inspector);

    // Am Anfang die erste Vocal-Spur auswählen, damit der Inspector etwas zeigt
    {
        auto tracks = te::getAudioTracks (*edit);
        te::AudioTrack* first = nullptr;
        for (auto t : tracks)
            if (t->getName().startsWithIgnoreCase ("Vocal")) { first = t; break; }
        if (first == nullptr && ! tracks.isEmpty()) first = tracks.getFirst();
        if (first != nullptr) arrange->selectTrack (first);
    }

    display = std::make_unique<TransportDisplay> (*edit);
    display->onBpmChanged = [this] (double bpm)
    {
        edit->getUndoManager().beginNewTransaction ("Tempo");
        edit->tempoSequence.getTempo (0)->setBpm (bpm);
        if (arrange) arrange->viewChanged();
    };
    addAndMakeVisible (*display);

    if (isNew)
        saveProject();

    updateButtons();
    updateTitle();
    resized();

    // Beim ersten Start: Plugins scannen anbieten
    if (engine.getPluginManager().knownPluginList.getNumTypes() == 0 && ! getSettings().getBoolValue ("askedForScan"))
    {
        getSettings().setValue ("askedForScan", true);
        juce::Timer::callAfterDelay (600, [safe = juce::Component::SafePointer<StudioComponent> (this)]
        {
            if (safe == nullptr) return;
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Plugins scannen?",
                "Damit Waves- und Mikser-Plugins im Mixer auftauchen, muss Mikser Studio sie einmal scannen.\n" +
                juce::String::fromUTF8 ("Das läuft in einem eigenen Prozess – stürzt ein Plugin ab, bleibt die App stabil."),
                "Jetzt scannen", juce::String::fromUTF8 ("Später"), nullptr,
                juce::ModalCallbackFunction::create ([safe] (int r) { if (r == 1 && safe != nullptr) safe->showPluginScanner(); }));
        });
    }
}

void StudioComponent::setupInputs (bool assignFirstInputToVocal)
{
    if (edit == nullptr)
        return;

    auto& dm = engine.getDeviceManager();

    // Jeder Eingang als Mono-Kanal (Mikro am Interface), Abhören automatisch wenn scharf
    for (int i = 0; i < dm.getNumWaveInDevices(); ++i)
    {
        if (auto wip = dm.getWaveInDevice (i))
        {
            wip->setChannelConfiguration (te::ChannelConfiguration::mono());
            wip->setEnabled (true);

            if (wip->getMonitorMode() == te::InputDevice::MonitorMode::off)
                wip->setMonitorMode (te::InputDevice::MonitorMode::automatic);
        }
    }

    edit->getTransport().ensureContextAllocated();

    if (assignFirstInputToVocal)
    {
        auto tracks = te::getAudioTracks (*edit);

        for (auto in : edit->getAllInputDevices())
        {
            if (in->getInputDevice().getDeviceType() == te::InputDevice::waveDevice && tracks.size() > 1)
            {
                [[maybe_unused]] auto r = in->setTarget (tracks[1]->itemID, true, nullptr, 0);
                in->setRecordingEnabled (tracks[1]->itemID, true);
                break;
            }
        }
    }

    edit->restartPlayback();
}

bool StudioComponent::closeProject()
{
    if (edit == nullptr)
        return true;

    setLowLatency (false);
    edit->getTransport().stop (false, true);
    te::EditFileOperations (*edit).save (true, true, false);
    setEdit (nullptr, false);
    return true;
}

void StudioComponent::newProject()
{
    auto* w = new juce::AlertWindow ("Neues Projekt", juce::String::fromUTF8 ("Wie soll der Song heißen?"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", "Song " + juce::Time::getCurrentTime().formatted ("%d.%m.%Y"));
    w->addButton ("Anlegen", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r != 1) return;

        auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty()) name = "Neuer Song";

        auto folder = getProjectsFolder().getNonexistentChildFile (name, {}, false);
        folder.createDirectory();

        closeProject();
        setEdit (te::createEmptyEdit (engine, folder.getChildFile (folder.getFileName() + ".mstudio")), true);
        showStatus (juce::String::fromUTF8 ("Projekt „") + folder.getFileName() + juce::String::fromUTF8 ("“ angelegt"));
    }), true);
}

void StudioComponent::openProject()
{
    auto fc = std::make_shared<juce::FileChooser> (juce::String::fromUTF8 ("Projekt öffnen"), getProjectsFolder(), "*.mstudio");
    fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                     [this, fc] (const juce::FileChooser&)
                     {
                         if (fc->getResult().existsAsFile())
                             openProjectFile (fc->getResult());
                     });
}

void StudioComponent::openProjectFile (const juce::File& f)
{
    closeProject();

    if (auto e = te::loadEditFromFile (engine, f))
    {
        setEdit (std::move (e), false);
        showStatus (juce::String::fromUTF8 ("Geöffnet: ") + f.getFileNameWithoutExtension());
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Fehler", juce::String::fromUTF8 ("Das Projekt konnte nicht geöffnet werden."));
    }
}

void StudioComponent::saveProject()
{
    if (edit == nullptr) return;

    te::EditFileOperations (*edit).save (true, true, false);
    showStatus ("Gespeichert");
    updateTitle();
}

void StudioComponent::saveProjectAs()
{
    if (edit == nullptr) return;

    auto fc = std::make_shared<juce::FileChooser> ("Projekt speichern unter", getProjectsFolder(), "*.mstudio");
    fc->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                     [this, fc] (const juce::FileChooser&)
                     {
                         auto f = fc->getResult().withFileExtension ("mstudio");
                         if (f == juce::File()) return;

                         te::EditFileOperations (*edit).saveAs (f, true, [this, f] (bool ok)
                         {
                             juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<StudioComponent> (this), f, ok]
                             {
                                 if (safe != nullptr && ok)
                                     safe->openProjectFile (f);
                             });
                         });
                     });
}

void StudioComponent::showAudioSettings()
{
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Audio-Einstellungen";
    o.dialogBackgroundColour = Theme::panel2;
    o.useNativeTitleBar = true;
    o.escapeKeyTriggersCloseButton = true;
    o.resizable = true;

    auto sel = new juce::AudioDeviceSelectorComponent (engine.getDeviceManager().deviceManager, 0, 64, 2, 64, false, false, false, false);
    sel->setSize (560, 520);
    o.content.setOwned (sel);
    o.launchAsync();
}

void StudioComponent::showPluginScanner()
{
    auto& pm = engine.getPluginManager();
    pm.setUsesSeparateProcessForScanning (true);

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Plugins (AU / VST3)";
    o.dialogBackgroundColour = Theme::panel2;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.useBottomRightCornerResizer = true;

    auto v = new juce::PluginListComponent (pm.pluginFormatManager, pm.knownPluginList,
                                            engine.getTemporaryFileManager().getTempFile ("PluginScanDeadMansPedal"),
                                            std::addressof (engine.getPropertyStorage().getPropertiesFile()), true);
    v->setSize (820, 600);
    o.content.setOwned (v);
    o.launchAsync();
}

//==============================================================================
void StudioComponent::importAudioFile (const juce::File& source, te::AudioTrack* target, te::TimePosition start)
{
    if (edit == nullptr || ! source.existsAsFile())
        return;

    // Datei ins Projekt kopieren, damit alles an einem Ort bleibt
    auto file = source;

    if (projectRoot.isDirectory() && ! source.isAChildOf (projectRoot))
    {
        auto audioDir = projectRoot.getChildFile ("Audio");
        audioDir.createDirectory();
        auto dest = audioDir.getChildFile (source.getFileName());

        if (! dest.existsAsFile() || dest.getSize() != source.getSize())
        {
            dest = audioDir.getNonexistentChildFile (source.getFileNameWithoutExtension(), source.getFileExtension(), false);
            source.copyFileTo (dest);
        }

        file = dest;
    }

    te::AudioFile af (engine, file);
    if (! af.isValid())
    {
        showStatus ("Datei kann nicht gelesen werden: " + source.getFileName());
        return;
    }

    edit->getUndoManager().beginNewTransaction ("Audio importieren");

    if (target == nullptr)
    {
        // Erste leere Spur nehmen ("Beat"), sonst neue Spur
        for (auto t : te::getAudioTracks (*edit))
        {
            if (t->getClips().isEmpty() && t->getName().containsIgnoreCase ("beat"))
            {
                target = t;
                break;
            }
        }

        if (target == nullptr)
        {
            addTrack (source.getFileNameWithoutExtension());
            target = te::getAudioTracks (*edit).getLast();
        }
    }

    const bool firstAudio = Helpers::getEndOfContent (*edit) == te::TimePosition();

    target->insertWaveClip (source.getFileNameWithoutExtension(), file,
                            { { start, start + te::TimeDuration::fromSeconds (af.getLength()) }, {} }, false);

    if (firstAudio)
    {
        if (auto bpm = Helpers::bpmFromFileName (source.getFileName()); bpm > 0.0)
        {
            edit->tempoSequence.getTempo (0)->setBpm (bpm);
            showStatus (juce::String::fromUTF8 ("Tempo aus Dateiname übernommen: ") + juce::String (bpm, 0) + " BPM");
        }
        else
        {
            showStatus (juce::String::fromUTF8 ("Beat geladen – BPM oben im Display per Doppelklick eintragen"));
        }

        // Song komplett sichtbar machen
        if (arrange != nullptr)
        {
            view.pixelsPerSecond = juce::jlimit (4.0, 200.0, (arrange->getLaneAreaWidth() - 40) / juce::jmax (10.0, af.getLength()));
            view.scrollSeconds = 0.0;
            arrange->viewChanged();
        }
    }
    else
    {
        showStatus ("Importiert: " + source.getFileName());
    }
}

void StudioComponent::addTrack (const juce::String& name)
{
    if (edit == nullptr) return;

    auto num = te::getAudioTracks (*edit).size();
    edit->getUndoManager().beginNewTransaction (juce::String::fromUTF8 ("Spur hinzufügen"));
    edit->ensureNumberOfAudioTracks (num + 1);

    if (auto t = te::getAudioTracks (*edit).getLast())
    {
        int vocalCount = 0;
        for (auto other : te::getAudioTracks (*edit))
            if (other->getName().startsWith ("Vocal"))
                ++vocalCount;

        t->setName (name.isNotEmpty() ? name : "Vocal " + juce::String (vocalCount + 1));
        t->setColour (Theme::trackColour (num));
    }
}

void StudioComponent::deleteTrack (te::AudioTrack& t)
{
    if (edit == nullptr) return;

    te::AudioTrack::Ptr keep (&t);
    edit->getUndoManager().beginNewTransaction (juce::String::fromUTF8 ("Spur löschen"));

    for (auto in : edit->getAllInputDevices())
        if (te::isOnTargetTrack (*in, t, 0))
            [[maybe_unused]] auto r = in->removeTarget (t.itemID, &edit->getUndoManager());

    edit->deleteTrack (&t);
}

//==============================================================================
void StudioComponent::togglePlay()
{
    if (edit == nullptr) return;

    auto& t = edit->getTransport();

    if (t.isPlaying())
    {
        const bool wasRecording = t.isRecording();
        t.stop (false, false);

        if (wasRecording)
        {
            applyTakeLogic();
            saveProject();
        }
    }
    else
    {
        t.play (false);
    }
}

void StudioComponent::toggleRecord()
{
    if (edit == nullptr) return;

    auto& t = edit->getTransport();

    if (t.isRecording())
    {
        t.stop (false, false);
        applyTakeLogic();
        saveProject();
        return;
    }

    // Mindestens eine Spur muss scharf sein
    bool anyArmed = false;
    for (auto in : edit->getAllInputDevices())
        for (auto target : in->getTargets())
            if (in->isRecordingEnabled (target))
                anyArmed = true;

    if (! anyArmed)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Keine Spur aufnahmebereit",
                                                juce::String::fromUTF8 ("Schalte bei einer Vocal-Spur den roten „R“-Knopf an und wähle den Eingang deines Interfaces."));
        return;
    }

    rememberClipsBeforeRecording();
    t.record (false);
}

void StudioComponent::rememberClipsBeforeRecording()
{
    clipsBeforeRecording.clear();

    if (edit != nullptr)
        for (auto t : te::getAudioTracks (*edit))
            for (auto c : t->getClips())
                clipsBeforeRecording.insert (c->itemID);
}

void StudioComponent::applyTakeLogic()
{
    // Neue Aufnahmen liegen „oben“: ältere Regionen werden an den Grenzen geteilt und
    // der überdeckte Teil stumm geschaltet. So bleiben alle Takes erhalten und lassen
    // sich per Rechtsklick > „Take wählen“ zurückholen (ähnlich wie Take-Ordner in Logic).
    auto run = [safe = juce::Component::SafePointer<StudioComponent> (this)]
    {
        if (safe == nullptr || safe->edit == nullptr)
            return;

        auto& before = safe->clipsBeforeRecording;
        int takeCounter = 0;

        for (auto t : te::getAudioTracks (*safe->edit))
        {
            juce::Array<te::Clip*> newClips, oldClips;

            for (auto c : t->getClips())
                (before.count (c->itemID) > 0 ? oldClips : newClips).add (c);

            for (auto n : newClips)
            {
                auto range = n->getPosition().time;

                for (int i = 0; i < oldClips.size(); ++i)
                {
                    auto o = oldClips[i];

                    if (o->isMuted() || ! o->getPosition().time.overlaps (range))
                        continue;

                    // vorderen Teil abtrennen
                    if (o->getPosition().getStart() < range.getStart() - 0.001s)
                        if (auto right = t->splitClip (*o, range.getStart()))
                        {
                            safe->clipsBeforeRecording.insert (right->itemID);
                            oldClips.add (right);
                            continue;   // der rechte Teil wird in einer späteren Runde behandelt
                        }

                    // hinteren Teil abtrennen
                    if (o->getPosition().getEnd() > range.getEnd() + 0.001s)
                        if (auto right = t->splitClip (*o, range.getEnd()))
                        {
                            safe->clipsBeforeRecording.insert (right->itemID);
                            oldClips.add (right);
                        }

                    if (o->getPosition().time.overlaps (range))
                        o->setMuted (true);
                }

                ++takeCounter;
            }
        }

        if (takeCounter > 0 && safe->arrange != nullptr)
            safe->arrange->rebuild();
    };

    run();
    juce::Timer::callAfterDelay (400, run);
    juce::Timer::callAfterDelay (1200, run);
}

void StudioComponent::setLowLatency (bool shouldBeOn)
{
    if (edit == nullptr)
    {
        lowLatencyBypassed.clear();
        return;
    }

    if (! shouldBeOn)
    {
        for (auto& p : lowLatencyBypassed)
            p->setEnabled (true);

        if (! lowLatencyBypassed.empty())
            showStatus (juce::String::fromUTF8 ("Low Latency aus – ") + juce::String ((int) lowLatencyBypassed.size()) + " Plugin(s) wieder aktiv");

        lowLatencyBypassed.clear();
        lowLatencyActive = false;
        updateButtons();
        return;
    }

    auto collect = [this] (te::PluginList& list, te::AudioTrack* t)
    {
        for (auto p : Helpers::getInsertPlugins (list, t))
        {
            if (p->isEnabled() && p->getLatencySeconds() > 0.0015)
            {
                p->setEnabled (false);
                lowLatencyBypassed.push_back (p);
            }
        }
    };

    // Plugins auf scharfen Spuren + Master-Kette
    for (auto t : te::getAudioTracks (*edit))
    {
        bool armed = false;
        for (auto in : edit->getAllInputDevices())
            if (te::isOnTargetTrack (*in, *t, 0) && in->isRecordingEnabled (t->itemID))
                armed = true;

        if (armed)
            collect (t->pluginList, t);
    }

    collect (edit->getMasterPluginList(), nullptr);

    lowLatencyActive = true;
    showStatus (lowLatencyBypassed.empty() ? juce::String (juce::String::fromUTF8 ("Low Latency an – keine Plugins mit Verzögerung gefunden"))
                                           : juce::String::fromUTF8 ("Low Latency an – ") + juce::String ((int) lowLatencyBypassed.size()) + " Plugin(s) umgangen");
    updateButtons();
}

void StudioComponent::splitSelected()
{
    if (edit == nullptr) return;

    auto pos = edit->getTransport().getPosition();
    edit->getUndoManager().beginNewTransaction ("Teilen");

    auto clips = selection.getItemsOfType<te::Clip>();

    // Nichts ausgewählt: alle Regionen der ausgewählten Spur unter dem Playhead
    if (clips.isEmpty() && arrange != nullptr)
        if (auto t = arrange->getSelectedTrack())
            for (auto c : t->getClips())
                clips.add (c);

    for (auto c : clips)
        if (c->getPosition().time.contains (pos) && pos > c->getPosition().getStart())
            if (auto ct = c->getClipTrack())
                ct->splitClip (*c, pos);
}

void StudioComponent::deleteSelected()
{
    if (edit == nullptr) return;

    auto clips = selection.getItemsOfType<te::Clip>();
    if (clips.isEmpty()) return;

    edit->getUndoManager().beginNewTransaction (juce::String::fromUTF8 ("Löschen"));
    selection.deselectAll();

    for (auto c : clips)
        c->removeFromParent();
}

//==============================================================================
void StudioComponent::exportAudio()
{
    if (edit == nullptr) return;

    if (Helpers::getEndOfContent (*edit) <= te::TimePosition())
    {
        showStatus (juce::String::fromUTF8 ("Nichts zu exportieren – erst einen Beat laden oder aufnehmen"));
        return;
    }

    auto* w = new juce::AlertWindow ("Exportieren", "Song als WAV-Datei rausrendern (mit allen Plugins und Master-Kette).",
                                     juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("what", { "Mixdown (eine Stereo-Datei)", "Stems (jede Spur einzeln)" }, "Was");
    w->addComboBox ("format", { "WAV 24 Bit", "WAV 16 Bit (CD / Upload)" }, "Format");
    w->addComboBox ("range", { "Ganzer Song", "Nur Cycle-Bereich" }, "Bereich");
    w->addComboBox ("loud", { juce::String::fromUTF8 ("Lautheit nicht verändern"), "-14 LUFS (Spotify / YouTube)", "-9 LUFS (laut, Rap-Master)" }, "Lautheit");

    for (auto id : { "what", "format", "range", "loud" })
        w->getComboBoxComponent (id)->setSelectedItemIndex (0);

    w->addButton ("Exportieren", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result != 1 || edit == nullptr) return;

        const bool stems = w->getComboBoxComponent ("what")->getSelectedItemIndex() == 1;
        const int bits = w->getComboBoxComponent ("format")->getSelectedItemIndex() == 0 ? 24 : 16;
        const bool cycleOnly = w->getComboBoxComponent ("range")->getSelectedItemIndex() == 1;
        const int loud = w->getComboBoxComponent ("loud")->getSelectedItemIndex();

        edit->getTransport().stop (false, true);

        te::Renderer::Parameters p (*edit);
        p.audioFormat = engine.getAudioFileFormatManager().getWavFormat();
        p.bitDepth = bits;
        p.ditheringEnabled = bits == 16;

        auto sr = engine.getDeviceManager().getSampleRate();
        p.sampleRateForAudio = sr > 0 ? sr : 44100.0;

        auto loop = edit->getTransport().getLoopRange();
        p.time = (cycleOnly && loop.getLength() > 0s) ? loop
                                                     : te::TimeRange (te::TimePosition(), Helpers::getEndOfContent (*edit));
        p.endAllowance = cycleOnly ? te::TimeDuration() : 4s;
        p.usePlugins = true;
        p.useMasterPlugins = ! stems;
        p.canRenderInMono = false;

        if (loud > 0 && ! stems)
        {
            p.shouldNormaliseByLUFS = true;
            p.normaliseToLevelDb = loud == 1 ? -14.0f : -9.0f;
            p.limitTruePeak = true;
            p.truePeakCeilingDb = -1.0f;
        }

        auto exportDir = projectRoot.isDirectory() ? projectRoot.getChildFile ("Export") : getProjectsFolder();
        exportDir.createDirectory();
        auto songName = projectRoot.isDirectory() ? projectRoot.getFileName() : juce::String ("Song");

        if (! stems)
        {
            auto fc = std::make_shared<juce::FileChooser> ("Mixdown speichern", exportDir.getChildFile (songName + ".wav"), "*.wav");
            fc->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this, fc, p] (const juce::FileChooser&) mutable
                             {
                                 auto f = fc->getResult();
                                 if (f == juce::File()) return;
                                 p.destFile = f.withFileExtension ("wav");
                                 startRender (p, {}, p.destFile);
                             });
        }
        else
        {
            auto stemDir = exportDir.getNonexistentChildFile (songName + " Stems", {}, false);
            stemDir.createDirectory();

            std::vector<te::Renderer::Parameters> queue;

            for (auto t : te::getAudioTracks (*edit))
            {
                if (t->getClips().isEmpty()) continue;

                auto sp = p;
                sp.tracksToDo = te::toBitSet ({ t });
                sp.destFile = stemDir.getChildFile (juce::File::createLegalFileName (t->getName()) + ".wav");
                queue.push_back (sp);
            }

            if (queue.empty()) return;

            auto first = queue.front();
            queue.erase (queue.begin());
            startRender (first, queue, stemDir);
        }
    }), true);
}

namespace
{
    struct RenderOverlay : public juce::Component, private juce::Timer
    {
        RenderOverlay (std::function<float()> getProgress, std::function<void()> cancel)
            : progressGetter (std::move (getProgress)), onCancel (std::move (cancel))
        {
            addAndMakeVisible (bar);
            addAndMakeVisible (cancelButton);
            cancelButton.onClick = [this] { if (onCancel) onCancel(); };
            startTimerHz (20);
        }

        void timerCallback() override   { progress = progressGetter ? (double) progressGetter() : 0.0; repaint(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.55f));
            auto box = getLocalBounds().withSizeKeepingCentre (420, 150).toFloat();
            g.setColour (Theme::panel2);
            g.fillRoundedRectangle (box, 10.0f);
            g.setColour (Theme::line);
            g.drawRoundedRectangle (box, 10.0f, 1.0f);
            g.setColour (Theme::text);
            g.setFont (Theme::font (16.0f, true));
            g.drawText (title, box.withHeight (50.0f).toNearestInt(), juce::Justification::centred);
        }

        void resized() override
        {
            auto box = getLocalBounds().withSizeKeepingCentre (420, 150);
            bar.setBounds (box.withTrimmedTop (55).withHeight (22).reduced (24, 0));
            cancelButton.setBounds (box.withTrimmedTop (95).withHeight (30).withSizeKeepingCentre (120, 30));
        }

        juce::String title { juce::String::fromUTF8 ("Exportiere…") };
        double progress = 0.0;
        juce::ProgressBar bar { progress };
        juce::TextButton cancelButton { "Abbrechen" };
        std::function<float()> progressGetter;
        std::function<void()> onCancel;
    };
}

void StudioComponent::startRender (te::Renderer::Parameters params, std::vector<te::Renderer::Parameters> queue, juce::File revealAfter)
{
    auto safe = juce::Component::SafePointer<StudioComponent> (this);
    auto remaining = (int) queue.size();

    auto overlay = std::make_unique<RenderOverlay> ([safe]() -> float
                                                    {
                                                        if (safe != nullptr && safe->renderHandle != nullptr)
                                                            return safe->renderHandle->getProgress();
                                                        return 0.0f;
                                                    },
                                                    [safe]
                                                    {
                                                        if (safe == nullptr) return;
                                                        safe->renderHandle.reset();
                                                        safe->renderOverlay.reset();
                                                        safe->showStatus ("Export abgebrochen");
                                                    });
    overlay->title = juce::String::fromUTF8 ("Exportiere „") + params.destFile.getFileNameWithoutExtension() + juce::String::fromUTF8 ("“")
                       + (remaining > 0 ? "  (noch " + juce::String (remaining) + ")" : juce::String());
    renderOverlay = std::move (overlay);
    addAndMakeVisible (*renderOverlay);
    renderOverlay->setBounds (getLocalBounds());

    renderHandle = te::EditRenderer::render (params, [safe, queue, revealAfter] (tl::expected<juce::File, std::string> result) mutable
    {
        juce::MessageManager::callAsync ([safe, queue, revealAfter, result]() mutable
        {
            if (safe == nullptr) return;

            safe->renderHandle.reset();

            if (! result)
            {
                safe->renderOverlay.reset();
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Export fehlgeschlagen",
                                                        juce::String (result.error()));
                return;
            }

            if (! queue.empty())
            {
                auto next = queue.front();
                queue.erase (queue.begin());
                safe->startRender (next, queue, revealAfter);
                return;
            }

            safe->renderOverlay.reset();
            safe->showStatus ("Export fertig: " + revealAfter.getFileName());
            if (! safe->selfTestMode)
                revealAfter.revealToUser();
        });
    });
}

//==============================================================================
juce::Array<juce::File> StudioComponent::getRecentProjects()
{
    juce::StringArray paths;
    paths.addLines (getSettings().getValue ("recentProjects"));

    juce::Array<juce::File> result;
    for (auto& p : paths)
        if (juce::File (p).existsAsFile())
            result.add (juce::File (p));

    return result;
}

void StudioComponent::addToRecent (const juce::File& f)
{
    juce::StringArray paths;
    paths.addLines (getSettings().getValue ("recentProjects"));
    paths.removeString (f.getFullPathName());
    paths.insert (0, f.getFullPathName());
    paths.removeEmptyStrings();
    while (paths.size() > 10)
        paths.remove (paths.size() - 1);
    getSettings().setValue ("recentProjects", paths.joinIntoString ("\n"));
}

namespace
{
    /** Startbildschirm wie bei Logic: neu, öffnen, zuletzt benutzt. */
    struct WelcomeOverlay : public juce::Component
    {
        WelcomeOverlay (juce::Array<juce::File> recentFiles, juce::File currentFile)
            : recent (std::move (recentFiles)), current (currentFile)
        {
            for (auto* b : { &newButton, &openButton, &continueButton })
                addAndMakeVisible (b);

            continueButton.setLabel (current.existsAsFile() ? juce::String::fromUTF8 ("Weiter mit „") + current.getFileNameWithoutExtension() + juce::String::fromUTF8 ("“")
                                                            : juce::String ("Los geht's"));
            newButton.onClick = [this] { if (onNew) onNew(); };
            openButton.onClick = [this] { if (onOpen) onOpen(); };
            continueButton.onClick = [this] { if (onClose) onClose(); };
            setWantsKeyboardFocus (true);
        }

        juce::Rectangle<int> getCard() const   { return getLocalBounds().withSizeKeepingCentre (760, 470); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colours::black.withAlpha (0.62f));

            auto card = getCard().toFloat();
            Theme::glow (g, card, Theme::accent2, 18.0f, 0.18f);
            juce::ColourGradient bg (Theme::panel2, card.getX(), card.getY(), Theme::bg, card.getRight(), card.getBottom(), false);
            g.setGradientFill (bg);
            g.fillRoundedRectangle (card, 18.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (card.reduced (0.5f), 18.0f, 1.0f);

            // linke Seite: Logo + Titel
            auto left = card.removeFromLeft (300.0f).reduced (34.0f, 36.0f);
            auto logo = left.removeFromTop (64.0f).withWidth (64.0f);
            juce::ColourGradient lg (Theme::accent, logo.getX(), logo.getY(), Theme::accent2, logo.getRight(), logo.getBottom(), false);
            g.setGradientFill (lg);
            g.fillRoundedRectangle (logo, 16.0f);
            Icons::draw (g, Icons::Type::waveform, logo.reduced (14.0f), juce::Colours::white, 2.4f);

            left.removeFromTop (22.0f);
            g.setColour (Theme::text);
            g.setFont (Theme::font (28.0f, Theme::Weight::bold));
            g.drawText ("Mikser Studio", left.removeFromTop (36.0f), juce::Justification::centredLeft);
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (13.5f));
            g.drawFittedText (juce::String::fromUTF8 ("Aufnehmen, mixen, mastern.\nBeat rein, Vocals drauf, fertig."),
                              left.removeFromTop (44.0f).toNearestInt(), juce::Justification::topLeft, 2);

            g.setColour (Theme::textFaint);
            g.setFont (Theme::font (11.0f));
            g.drawText (juce::String::fromUTF8 ("by Avko  ·  v") + juce::String (JUCE_APPLICATION_VERSION_STRING), left.removeFromBottom (16.0f), juce::Justification::bottomLeft);

            // rechte Seite: zuletzt benutzt
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawVerticalLine ((int) card.getX(), card.getY() + 30.0f, card.getBottom() - 30.0f);

            auto list = getListArea();
            Theme::drawCaps (g, "Zuletzt benutzt", list.removeFromTop (22), juce::Justification::centredLeft);

            if (recent.isEmpty())
            {
                g.setColour (Theme::textFaint);
                g.setFont (Theme::font (13.0f));
                g.drawText ("Noch keine Projekte", list.removeFromTop (40), juce::Justification::centredLeft);
            }

            for (int i = 0; i < juce::jmin (6, recent.size()); ++i)
            {
                auto row = getRowArea (i).toFloat();
                if (i == hoverRow)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.06f));
                    g.fillRoundedRectangle (row, 8.0f);
                }

                auto f = recent[i];
                auto iconArea = row.removeFromLeft (40.0f).reduced (9.0f);
                Icons::draw (g, Icons::Type::music, iconArea, f == current ? Theme::accent : Theme::textDim, 1.6f);

                g.setColour (Theme::text);
                g.setFont (Theme::font (13.5f, Theme::Weight::semibold));
                g.drawText (f.getFileNameWithoutExtension(), row.removeFromTop (row.getHeight() * 0.55f).toNearestInt(), juce::Justification::bottomLeft, true);
                g.setColour (Theme::textFaint);
                g.setFont (Theme::font (11.0f));
                g.drawText (f.getLastModificationTime().formatted ("%d.%m.%Y  %H:%M"), row.toNearestInt(), juce::Justification::topLeft, true);
            }
        }

        juce::Rectangle<int> getListArea() const
        {
            auto card = getCard();
            card.removeFromLeft (300);
            auto r = card.reduced (28, 34);
            r.removeFromBottom (58);
            return r;
        }

        juce::Rectangle<int> getRowArea (int i) const
        {
            auto r = getListArea().withTrimmedTop (28);
            return r.withHeight (46).translated (0, i * 48);
        }

        void resized() override
        {
            auto card = getCard();
            auto left = card.removeFromLeft (300).reduced (34, 36);
            left.removeFromTop (64 + 22 + 36 + 44 + 18);
            newButton.setBounds (left.removeFromTop (36));
            left.removeFromTop (8);
            openButton.setBounds (left.removeFromTop (36));

            auto bottom = card.reduced (28, 34).removeFromBottom (40);
            continueButton.setBounds (bottom.removeFromRight (juce::jmin (bottom.getWidth(), 300)));
        }

        int rowAt (juce::Point<int> p) const
        {
            for (int i = 0; i < juce::jmin (6, recent.size()); ++i)
                if (getRowArea (i).contains (p))
                    return i;
            return -1;
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            auto r = rowAt (e.getPosition());
            if (r != hoverRow) { hoverRow = r; repaint(); }
            setMouseCursor (r >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }

        void mouseExit (const juce::MouseEvent&) override  { hoverRow = -1; repaint(); }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (auto r = rowAt (e.getPosition()); r >= 0)
            {
                if (recent[r] == current) { if (onClose) onClose(); }
                else if (onOpenFile) onOpenFile (recent[r]);
            }
            else if (! getCard().contains (e.getPosition()) && onClose)
            {
                onClose();
            }
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey || k == juce::KeyPress::returnKey) { if (onClose) onClose(); return true; }
            return false;
        }

        juce::Array<juce::File> recent;
        juce::File current;
        int hoverRow = -1;
        PillButton newButton { "Neues Projekt", Icons::Type::plus, Theme::accent },
                   openButton { juce::String::fromUTF8 ("Projekt öffnen…"), Icons::Type::folder, Theme::accent },
                   continueButton { "Weiter", Icons::Type::play, Theme::accent, PillButton::Style::primary };
        std::function<void()> onNew, onOpen, onClose;
        std::function<void (const juce::File&)> onOpenFile;
    };
}

void StudioComponent::showWelcome()
{
    auto current = edit != nullptr && edit->editFileRetriever ? edit->editFileRetriever() : juce::File();
    auto w = std::make_unique<WelcomeOverlay> (getRecentProjects(), current);
    auto safe = juce::Component::SafePointer<StudioComponent> (this);

    w->onClose = [safe] { if (safe != nullptr) safe->hideWelcome(); };
    w->onNew = [safe] { if (safe != nullptr) { safe->hideWelcome(); safe->newProject(); } };
    w->onOpen = [safe] { if (safe != nullptr) { safe->hideWelcome(); safe->openProject(); } };
    w->onOpenFile = [safe] (const juce::File& f)
    {
        if (safe == nullptr) return;
        auto file = f;
        safe->hideWelcome();
        safe->openProjectFile (file);
    };

    welcome = std::move (w);
    addAndMakeVisible (*welcome);
    welcome->setBounds (getLocalBounds());
    welcome->toFront (true);
}

void StudioComponent::hideWelcome()
{
    if (welcome != nullptr)
    {
        // erst nach dem aktuellen Klick löschen
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<StudioComponent> (this)]
        {
            if (safe != nullptr) { safe->welcome.reset(); safe->grabKeyboardFocus(); }
        });
        welcome->setVisible (false);
    }
}

//==============================================================================
void StudioComponent::showProjectMenu()
{
    juce::PopupMenu m;
    m.addItem (juce::String::fromUTF8 ("Neues Projekt…   ⌘N"), [this] { newProject(); });
    m.addItem (juce::String::fromUTF8 ("Öffnen…   ⌘O"), [this] { openProject(); });
    {
        juce::PopupMenu recentMenu;
        for (auto f : getRecentProjects())
            recentMenu.addItem (f.getFileNameWithoutExtension(), [this, f] { openProjectFile (f); });
        m.addSubMenu ("Zuletzt benutzt", recentMenu, recentMenu.getNumItems() > 0);
    }
    m.addItem ("Startbildschirm", [this] { showWelcome(); });
    m.addItem (juce::String::fromUTF8 ("Speichern   ⌘S"), [this] { saveProject(); });
    m.addItem (juce::String::fromUTF8 ("Speichern unter…"), [this] { saveProjectAs(); });
    m.addItem ("Projektordner im Finder zeigen", [this] { if (projectRoot.isDirectory()) projectRoot.revealToUser(); });
    m.addSeparator();
    m.addItem (juce::String::fromUTF8 ("Exportieren…   ⌘E"), [this] { exportAudio(); });
    m.addSeparator();
    m.addItem (juce::String::fromUTF8 ("Audio-Einstellungen…"), [this] { showAudioSettings(); });
    m.addItem (juce::String::fromUTF8 ("Plugins scannen…"), [this] { showPluginScanner(); });
    m.addSeparator();
    m.addItem (juce::String::fromUTF8 ("Tastenkürzel anzeigen"), []
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, juce::String::fromUTF8 ("Tastenkürzel"),
            "Leertaste   Play / Stop\n"
            "R   Aufnahme\n"
            "Enter   Zum Anfang\n"
            "C   Cycle an/aus\n"
            "K   Metronom\n"
            "X   Mixer ein/aus\n"
            "S   Region am Playhead teilen\n" +
            juce::String::fromUTF8 ("⌫   Region löschen\n") +
            juce::String::fromUTF8 ("⌘Z / ⇧⌘Z   Rückgängig / Wiederholen\n") +
            juce::String::fromUTF8 ("⌘T   Neue Spur\n") +
            juce::String::fromUTF8 ("⌘ + Scrollen   Zoom\n") +
            juce::String::fromUTF8 ("⌘S   Speichern   ·   ⌘E   Exportieren"));
    });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (projectButton));
}

juce::StringArray StudioComponent::getMenuBarNames()
{
    return { "Ablage", "Bearbeiten", "Transport" };
}

juce::PopupMenu StudioComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;

    if (index == 0)
    {
        m.addItem (juce::String::fromUTF8 ("Neues Projekt…"), [this] { newProject(); });
        m.addItem (juce::String::fromUTF8 ("Öffnen…"), [this] { openProject(); });
        m.addItem ("Speichern", [this] { saveProject(); });
        m.addItem (juce::String::fromUTF8 ("Speichern unter…"), [this] { saveProjectAs(); });
        m.addSeparator();
        m.addItem (juce::String::fromUTF8 ("Beat / Audio laden…"), [this] { importButton.triggerClick(); });
        m.addItem (juce::String::fromUTF8 ("Exportieren…"), [this] { exportAudio(); });
        m.addSeparator();
        m.addItem (juce::String::fromUTF8 ("Audio-Einstellungen…"), [this] { showAudioSettings(); });
        m.addItem (juce::String::fromUTF8 ("Plugins scannen…"), [this] { showPluginScanner(); });
    }
    else if (index == 1)
    {
        m.addItem (juce::String::fromUTF8 ("Rückgängig"), edit != nullptr && edit->getUndoManager().canUndo(), false, [this] { edit->getUndoManager().undo(); });
        m.addItem ("Wiederholen", edit != nullptr && edit->getUndoManager().canRedo(), false, [this] { edit->getUndoManager().redo(); });
        m.addSeparator();
        m.addItem ("Region am Playhead teilen", [this] { splitSelected(); });
        m.addItem (juce::String::fromUTF8 ("Region löschen"), [this] { deleteSelected(); });
        m.addSeparator();
        m.addItem ("Neue Spur", [this] { addTrack(); });
    }
    else
    {
        m.addItem ("Play / Stop", [this] { togglePlay(); });
        m.addItem ("Aufnahme", [this] { toggleRecord(); });
        m.addItem ("Zum Anfang", [this] { if (edit) edit->getTransport().setPosition (0s); });
        m.addItem ("Cycle", [this] { cycleButton.triggerClick(); });
        m.addItem ("Metronom", [this] { metronomeButton.triggerClick(); });
        m.addItem ("Low-Latency-Modus", [this] { lowLatencyButton.triggerClick(); });
    }

    return m;
}

//==============================================================================
bool StudioComponent::keyPressed (const juce::KeyPress& key)
{
    if (edit == nullptr)
        return false;

    const auto cmd = juce::ModifierKeys::commandModifier;
    auto& um = edit->getUndoManager();

    if (key == juce::KeyPress::spaceKey)                                   { togglePlay(); return true; }
    if (key == juce::KeyPress ('r'))                                       { toggleRecord(); return true; }
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::homeKey) { edit->getTransport().setPosition (0s); return true; }
    if (key == juce::KeyPress ('c'))                                       { cycleButton.triggerClick(); return true; }
    if (key == juce::KeyPress ('k'))                                       { metronomeButton.triggerClick(); return true; }
    if (key == juce::KeyPress ('x'))                                       { mixerButton.triggerClick(); return true; }
    if (key == juce::KeyPress ('i'))                                       { inspectorButton.triggerClick(); return true; }
    if (key == juce::KeyPress::escapeKey && welcome != nullptr)            { hideWelcome(); return true; }
    if (key == juce::KeyPress ('s'))                                       { splitSelected(); return true; }
    if (key == juce::KeyPress::backspaceKey || key == juce::KeyPress::deleteKey) { deleteSelected(); return true; }
    if (key == juce::KeyPress ('z', cmd, 0))                               { um.undo(); return true; }
    if (key == juce::KeyPress ('z', cmd | juce::ModifierKeys::shiftModifier, 0)) { um.redo(); return true; }
    if (key == juce::KeyPress ('s', cmd, 0))                               { saveProject(); return true; }
    if (key == juce::KeyPress ('e', cmd, 0))                               { exportAudio(); return true; }
    if (key == juce::KeyPress ('n', cmd, 0))                               { newProject(); return true; }
    if (key == juce::KeyPress ('o', cmd, 0))                               { openProject(); return true; }
    if (key == juce::KeyPress ('t', cmd, 0))                               { addTrack(); return true; }
    if (key == juce::KeyPress ('+', cmd, 0) || key == juce::KeyPress ('=', cmd, 0)) { if (arrange) arrange->zoom (1.4, 0.0f); return true; }
    if (key == juce::KeyPress ('-', cmd, 0))                               { if (arrange) arrange->zoom (1.0 / 1.4, 0.0f); return true; }
    if (key == juce::KeyPress::leftKey)  { edit->getTransport().setPosition (juce::jmax (te::TimePosition(), edit->getTransport().getPosition() - 1s)); return true; }
    if (key == juce::KeyPress::rightKey) { edit->getTransport().setPosition (edit->getTransport().getPosition() + 1s); return true; }

    return false;
}

//==============================================================================
void StudioComponent::updateButtons()
{
    if (edit == nullptr) return;

    auto& t = edit->getTransport();
    playButton.setToggleState (t.isPlaying() && ! t.isRecording(), juce::dontSendNotification);
    playButton.setIcon (t.isPlaying() ? Icons::Type::stop : Icons::Type::play);
    recordButton.setToggleState (t.isRecording(), juce::dontSendNotification);
    cycleButton.setToggleState (t.looping.get(), juce::dontSendNotification);
    metronomeButton.setToggleState (edit->clickTrackEnabled.get(), juce::dontSendNotification);
    countInButton.setToggleState (edit->getCountInMode() != te::Edit::CountIn::none, juce::dontSendNotification);
    snapButton.setToggleState (view.snapToGrid, juce::dontSendNotification);
    lowLatencyButton.setToggleState (lowLatencyActive, juce::dontSendNotification);
    mixerButton.setToggleState (mixerVisible, juce::dontSendNotification);
    inspectorButton.setToggleState (inspectorVisible, juce::dontSendNotification);
}

void StudioComponent::updateTitle()
{
    juce::String title ("Mikser Studio");

    if (edit != nullptr && projectRoot != juce::File())
        title = projectRoot.getFileName() + (edit->hasChangedSinceSaved() ? juce::String::fromUTF8 ("  •") : "") + juce::String::fromUTF8 ("  —  Mikser Studio");

    if (edit != nullptr && projectRoot != juce::File())
        projectButton.setProject (projectRoot.getFileName(), edit->hasChangedSinceSaved());

    if (title != lastTitle)
    {
        lastTitle = title;
        if (onTitleChanged)
            onTitleChanged (title);
    }
}

void StudioComponent::showStatus (const juce::String& s)
{
    statusLabel.setText (s, juce::dontSendNotification);
    statusCounter = 60;
}

void StudioComponent::timerCallback()
{
    updateTitle();

    // Tastenkürzel sollen immer ankommen: Fokus zurückholen, wenn niemand ihn hat
    if (auto* top = getTopLevelComponent())
        if (juce::Process::isForegroundProcess() && top->isShowing()
             && juce::Component::getCurrentlyFocusedComponent() == nullptr
             && juce::Component::getCurrentlyModalComponent() == nullptr)
            grabKeyboardFocus();

    if (statusCounter > 0 && --statusCounter == 0)
        statusLabel.setText ({}, juce::dontSendNotification);

    // Autosave alle 60 Sekunden (nicht während der Aufnahme)
    if (edit != nullptr && ++autosaveCounter >= 600)
    {
        autosaveCounter = 0;

        if (edit->hasChangedSinceSaved() && ! edit->getTransport().isRecording())
        {
            te::EditFileOperations (*edit).save (true, true, false);
            showStatus ("Automatisch gespeichert");
        }
    }
}

void StudioComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &engine.getDeviceManager())
    {
        // Interface gewechselt -> Eingänge neu einrichten
        setupInputs (false);
        if (arrange) arrange->rebuild();
        return;
    }

    updateButtons();

    // Low Latency automatisch zurücknehmen, wenn die Aufnahme endet
    if (edit != nullptr && ! edit->getTransport().isRecording() && ! lowLatencyBypassed.empty()
         && getSettings().getBoolValue ("lowLatencyAutoOff", false))
        setLowLatency (false);
}

//==============================================================================
void StudioComponent::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);

    auto bar = getLocalBounds().removeFromTop (toolbarHeight).toFloat();
    juce::ColourGradient grad (juce::Colour (0xff1f2026), 0, 0, juce::Colour (0xff17181c), 0, bar.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (bar);
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine ((int) bar.getBottom() - 1, 0.0f, (float) getWidth());

    // Kapsel hinter den Transport-Knöpfen
    if (! transportCapsule.isEmpty())
        Theme::drawPanel (g, transportCapsule.toFloat(), 11.0f, Theme::panel, true);
}

void StudioComponent::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (toolbarHeight).reduced (14, 12);

    projectButton.setBounds (bar.removeFromLeft (210));
    bar.removeFromLeft (8);
    importButton.setBounds (bar.removeFromLeft (122));

    auto right = bar.removeFromRight (400);
    exportButton.setBounds (right.removeFromRight (128));
    right.removeFromRight (8);
    mixerButton.setBounds (right.removeFromRight (90));
    right.removeFromRight (6);
    inspectorButton.setBounds (right.removeFromRight (right.getHeight()));
    right.removeFromRight (10);
    statusLabel.setBounds (right);

    // Mitte: Transport-Kapsel + Display + Schalter
    const int btn = bar.getHeight() - 6;
    const int capsuleW = 4 * btn + 3 * 2 + 10;
    const int displayW = 330;
    const int togglesW = 4 * (bar.getHeight()) + 3 * 6;
    auto centreW = juce::jmin (bar.getWidth(), capsuleW + 12 + displayW + 12 + togglesW);
    auto centre = bar.withSizeKeepingCentre (centreW, bar.getHeight());

    transportCapsule = centre.removeFromLeft (capsuleW);
    {
        auto c = transportCapsule.reduced (5, 3);
        for (auto* b : std::initializer_list<juce::Component*> { &toStartButton, &playButton, &recordButton, &cycleButton })
        {
            b->setBounds (c.removeFromLeft (btn));
            c.removeFromLeft (2);
        }
    }

    centre.removeFromLeft (12);
    if (display != nullptr)
        display->setBounds (centre.removeFromLeft (displayW));
    centre.removeFromLeft (12);

    for (auto* b : std::initializer_list<juce::Component*> { &metronomeButton, &countInButton, &snapButton, &lowLatencyButton })
    {
        b->setBounds (centre.removeFromLeft (centre.getHeight()).reduced (1, 1));
        centre.removeFromLeft (6);
    }

    if (mixer != nullptr)
    {
        mixer->setVisible (mixerVisible);
        divider.setVisible (mixerVisible);

        if (mixerVisible)
        {
            mixer->setBounds (r.removeFromBottom (juce::jlimit (220, juce::jmax (220, r.getHeight() - 220), mixerHeight)));
            divider.setBounds (r.removeFromBottom (7));
        }
    }

    if (inspector != nullptr)
    {
        inspector->setVisible (inspectorVisible);
        if (inspectorVisible)
            inspector->setBounds (r.removeFromLeft (InspectorView::preferredWidth));
    }

    if (arrange != nullptr)
        arrange->setBounds (r);

    if (renderOverlay != nullptr)
        renderOverlay->setBounds (getLocalBounds());

    if (welcome != nullptr)
        welcome->setBounds (getLocalBounds());

    repaint (getLocalBounds().removeFromTop (toolbarHeight));
}

//==============================================================================
void StudioComponent::runSelfTest (juce::File beat, juce::File vocal, juce::File outDir)
{
    auto log = [outDir] (const juce::String& line)
    {
        outDir.getChildFile ("selftest.log").appendText (line + "\n");
        DBG (line);
    };

    selfTestMode = true;
    welcome.reset();
    outDir.createDirectory();
    outDir.getChildFile ("selftest.log").deleteFile();

    // frisches Projekt im Testordner
    closeProject();
    auto projDir = outDir.getChildFile ("Testsong");
    projDir.deleteRecursively();
    projDir.createDirectory();
    setEdit (te::createEmptyEdit (engine, projDir.getChildFile ("Testsong.mstudio")), true);

    importAudioFile (beat, nullptr, {});
    log ("BPM nach Import: " + juce::String (edit->tempoSequence.getTempo (0)->getBpm()));

    auto tracks = te::getAudioTracks (*edit);
    log ("Spuren: " + juce::String (tracks.size()));

    // zwei "Takes" auf Vocal 1 simulieren, der zweite liegt im ersten
    importAudioFile (vocal, tracks[1], edit->tempoSequence.toTime (te::tempo::BarsAndBeats { 2 }));
    rememberClipsBeforeRecording();
    // "Punch-in": kurze zweite Aufnahme mitten in den ersten Take
    if (auto c = tracks[1]->insertWaveClip ("Take 2", vocal, { { edit->tempoSequence.toTime (te::tempo::BarsAndBeats { 3 }),
                                                                  edit->tempoSequence.toTime (te::tempo::BarsAndBeats { 4 }) }, {} }, false))
        log (juce::String::fromUTF8 ("Punch-In-Take eingefügt"));
    applyTakeLogic();
    {
        int muted = 0;
        for (auto c : tracks[1]->getClips()) if (c->isMuted()) ++muted;
        log ("Regionen Vocal 1 nach Take-Logik: " + juce::String (tracks[1]->getClips().size()) + " (stumm: " + juce::String (muted) + ")");
    }

    // Plugins: eingebaute Effekte als Ersatz für Waves (auf CI gibt es keine)
    auto addPlugin = [this] (te::PluginList& list, const juce::String& type, int index)
    {
        if (auto p = edit->getPluginCache().createNewPlugin (type, {}))
        {
            list.insertPlugin (p, index, nullptr);
            return true;
        }
        return false;
    };

    log ("EQ auf Vocal: " + juce::String (addPlugin (tracks[1]->pluginList, te::EqualiserPlugin::xmlTypeName, 0) ? "ok" : "FEHLER"));
    log ("Kompressor auf Vocal: " + juce::String (addPlugin (tracks[1]->pluginList, te::CompressorPlugin::xmlTypeName, 1) ? "ok" : "FEHLER"));
    log ("Reverb auf Vocal: " + juce::String (addPlugin (tracks[1]->pluginList, te::ReverbPlugin::xmlTypeName, 2) ? "ok" : "FEHLER"));
    // mehr als 5 Inserts müssen gehen
    for (auto type : { te::DelayPlugin::xmlTypeName, te::ChorusPlugin::xmlTypeName, te::PhaserPlugin::xmlTypeName,
                       te::LowPassPlugin::xmlTypeName, te::EqualiserPlugin::xmlTypeName })
        addPlugin (tracks[1]->pluginList, type, Helpers::getInsertPlugins (tracks[1]->pluginList, tracks[1]).size());
    log ("Kompressor auf Master: " + juce::String (addPlugin (edit->getMasterPluginList(), te::CompressorPlugin::xmlTypeName, 0) ? "ok" : "FEHLER"));
    log ("Inserts Vocal 1: " + juce::String (Helpers::getInsertPlugins (tracks[1]->pluginList, tracks[1]).size()));

    tracks[1]->getVolumePlugin()->setVolumeDb (-3.0f);
    tracks[0]->getVolumePlugin()->setPan (0.0f);

    // Teilen am Playhead
    auto splitPos = edit->tempoSequence.toTime (te::tempo::BarsAndBeats { 4 });
    edit->getTransport().setPosition (splitPos);
    selection.selectOnly (tracks[0]->getClips().getFirst());
    splitSelected();
    log ("Regionen Beat nach Teilen: " + juce::String (tracks[0]->getClips().size()));

    edit->getUndoManager().undo();
    log (juce::String::fromUTF8 ("Regionen Beat nach Rückgängig: ") + juce::String (tracks[0]->getClips().size()));

    // Low Latency (eingebaute Effekte haben keine Latenz -> 0 umgangen)
    setLowLatency (true);
    log ("Low Latency umgangen: " + juce::String ((int) lowLatencyBypassed.size()));
    setLowLatency (false);

    saveProject();
    log ("Projektdatei: " + juce::String (projDir.getChildFile ("Testsong.mstudio").existsAsFile() ? "ok" : "FEHLT"));

    // Neu laden
    openProjectFile (projDir.getChildFile ("Testsong.mstudio"));
    tracks = te::getAudioTracks (*edit);
    log ("Nach Neuladen: Spuren " + juce::String (tracks.size()) + ", Vocal-Inserts "
         + juce::String (Helpers::getInsertPlugins (tracks[1]->pluginList, tracks[1]).size())
         + ", Master-Inserts " + juce::String (Helpers::getInsertPlugins (edit->getMasterPluginList(), nullptr).size()));

    // Export: Mixdown -14 LUFS und Stems
    te::Renderer::Parameters p (*edit);
    p.audioFormat = engine.getAudioFileFormatManager().getWavFormat();
    p.bitDepth = 24;
    p.sampleRateForAudio = 44100.0;
    p.time = te::TimeRange (te::TimePosition(), Helpers::getEndOfContent (*edit));
    p.usePlugins = true;
    p.useMasterPlugins = true;
    p.canRenderInMono = false;
    p.shouldNormaliseByLUFS = true;
    p.normaliseToLevelDb = -14.0f;
    p.limitTruePeak = true;
    p.truePeakCeilingDb = -1.0f;
    p.destFile = outDir.getChildFile ("mixdown.wav");
    p.destFile.deleteFile();

    auto stemDir = outDir.getChildFile ("Stems");
    stemDir.deleteRecursively();
    stemDir.createDirectory();

    std::vector<te::Renderer::Parameters> queue;
    for (auto t : tracks)
    {
        auto sp = p;
        sp.shouldNormaliseByLUFS = false;
        sp.useMasterPlugins = false;
        sp.tracksToDo = te::toBitSet ({ t });
        sp.destFile = stemDir.getChildFile (t->getName() + ".wav");
        queue.push_back (sp);
    }

    startRender (p, queue, stemDir);

    auto safe = juce::Component::SafePointer<StudioComponent> (this);
    auto waiter = std::make_shared<std::function<void()>>();
    *waiter = [safe, waiter, log, outDir, stemDir]
    {
        if (safe == nullptr) return;

        if (safe->renderOverlay != nullptr)
        {
            juce::Timer::callAfterDelay (200, *waiter);
            return;
        }

        auto mix = outDir.getChildFile ("mixdown.wav");
        log ("Mixdown: " + juce::String (mix.existsAsFile() ? juce::String (mix.getSize() / 1024) + " KB" : juce::String ("FEHLT")));

        for (auto f : stemDir.findChildFiles (juce::File::findFiles, false, "*.wav"))
            log ("Stem: " + f.getFileName() + " " + juce::String (f.getSize() / 1024) + " KB");

        log ("FERTIG");
    };

    juce::Timer::callAfterDelay (300, *waiter);
}
