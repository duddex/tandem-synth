#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include <BinaryData.h>

namespace
{
class TandemApp final : public juce::JUCEApplication
{
public:
    TandemApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Tandem";
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName = "~/.config";
       #endif
        settings.setStorageParameters (options);
    }

    const juce::String getApplicationName() override     { return "Tandem"; }
    const juce::String getApplicationVersion() override  { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override           { return true; }

    void initialise (const juce::String&) override
    {
        window = std::make_unique<juce::StandaloneFilterWindow> (
            getApplicationName(), juce::Colour (0xff17333a), settings.getUserSettings(),
            false, juce::String(), nullptr,
            juce::Array<juce::StandalonePluginHolder::PluginInOuts>(),
            true /* open every MIDI input, also when plugged in later */);
        window->setVisible (true);

        // For the title bar, and for window managers that ask the window itself
        // (on Linux nothing else carries the icon).
        const auto icon = juce::ImageCache::getFromMemory (BinaryData::tandem_png, BinaryData::tandem_pngSize);
        window->setIcon (icon);
        if (auto* peer = window->getPeer())
            peer->setIcon (icon);
    }

    void shutdown() override
    {
        window = nullptr;
        settings.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr)
            window->pluginHolder->savePluginState();
        quit();
    }

private:
    juce::ApplicationProperties settings;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};
} // namespace

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication()  { return new TandemApp(); }
