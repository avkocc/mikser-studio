#include "Common.h"
#include "Theme.h"
#include "PluginWindow.h"
#include "StudioComponent.h"

//==============================================================================
class MikserStudioApplication : public juce::JUCEApplication
{
public:
    MikserStudioApplication() = default;

    const juce::String getApplicationName() override       { return "Mikser Studio"; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override             { return true; }   // nötig für den Plugin-Scan-Prozess

    void initialise (const juce::String& commandLine) override
    {
        // Wird die App als Plugin-Scanner gestartet, nur scannen – kein Fenster
        if (te::PluginManager::startChildProcessPluginScan (commandLine))
        {
            isScannerProcess = true;
            return;
        }

        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        engine = std::make_unique<te::Engine> ("Mikser Studio", std::make_unique<ExtendedUIBehaviour>(), nullptr);
        engine->getPluginManager().setUsesSeparateProcessForScanning (true);

        mainWindow = std::make_unique<MainWindow> (*engine);

        // Funktionstest: --selftest "beat.wav" "vocal.wav" "ausgabeordner"
        if (commandLine.contains ("--selftest"))
        {
            juce::StringArray args;
            args.addTokens (commandLine, true);
            args.trim();
            for (auto& a : args) a = a.unquoted();
            auto idx = args.indexOf ("--selftest");

            if (idx >= 0 && args.size() > idx + 3)
            {
                auto beat = juce::File (args[idx + 1]), vocal = juce::File (args[idx + 2]), out = juce::File (args[idx + 3]);
                juce::Timer::callAfterDelay (1500, [this, beat, vocal, out]
                {
                    if (mainWindow != nullptr)
                        mainWindow->studio->runSelfTest (beat, vocal, out);
                });
            }
        }
    }

    void shutdown() override
    {
        if (isScannerProcess)
            return;

       #if JUCE_MAC
        juce::MenuBarModel::setMacMainMenu (nullptr);
       #endif

        mainWindow = nullptr;
        engine = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override   { quit(); }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (mainWindow != nullptr)
        {
            auto f = juce::File (commandLine.unquoted().trim());
            if (f.hasFileExtension ("mstudio") && f.existsAsFile())
                mainWindow->studio->openProjectFile (f);
        }
    }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (te::Engine& engine)
            : DocumentWindow ("Mikser Studio", Theme::bg, juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            studio = new StudioComponent (engine);
            studio->onTitleChanged = [this] (const juce::String& t) { setName (t); };
            setContentOwned (studio, true);

           #if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu (studio);
           #endif

            setResizable (true, false);
            setResizeLimits (1100, 640, 10000, 10000);
            centreWithSize (juce::jmin (1600, (int) juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.getWidth() - 40),
                            juce::jmin (980, (int) juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.getHeight() - 40));
            setVisible (true);
            studio->grabKeyboardFocus();
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

        StudioComponent* studio = nullptr;
    };

    StudioLookAndFeel lookAndFeel;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<MainWindow> mainWindow;
    bool isScannerProcess = false;
};

START_JUCE_APPLICATION (MikserStudioApplication)
