#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace viperhost
{
class Standalone final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }

    void initialise(const juce::String&) override
    {
        // Other ViPER4Host builds may already own the default settings path.
        juce::PropertiesFile::Options options;
        options.applicationName = getApplicationName();
        options.folderName = "ViPER4Host-Standalone";
        options.filenameSuffix = ".settings";
        properties.setStorageParameters(options);

        const auto background = juce::LookAndFeel::getDefaultLookAndFeel()
                                    .findColour(juce::ResizableWindow::backgroundColourId);
        window = std::make_unique<juce::StandaloneFilterWindow>(
            getApplicationName(),background,properties.getUserSettings(),false);
        window->setVisible(true);
    }

    void systemRequestedQuit() override
    {
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay(100,[]{
                if (auto* app = getInstance()) app->systemRequestedQuit();
            });
            return;
        }
        if (window) window->pluginHolder->savePluginState();
        quit();
    }

    void shutdown() override
    {
        window.reset();
        properties.saveIfNeeded();
    }

private:
    juce::ApplicationProperties properties;
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};
}

JUCE_CREATE_APPLICATION_DEFINE(viperhost::Standalone)
