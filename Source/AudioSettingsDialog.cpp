#include "AudioSettingsDialog.h"
#include "Utf8Text.h"

namespace AudioSettingsDialog
{
    class AudioSettingsContent : public juce::Component
    {
    public:
        explicit AudioSettingsContent(juce::AudioDeviceManager& deviceManager)
        {
            selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
                deviceManager,
                0, 0,
                0, 2,
                false,
                false,
                true,
                false);
            addAndMakeVisible(*selector);
            setSize(640, 620);
        }

        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colours::white);
            g.setFont(juce::FontOptions(15.0f));
            g.drawFittedText(
                utf8Text("出力はステレオペアを1つ使います。ReaperがCH5-6のときは、下の一覧かメイン画面の「出力」から CH3-4 を選んでください。ASIOデバイスを選ぶと、3ch以降も一覧に出ます。"),
                getLocalBounds().reduced(8).removeFromTop(52),
                juce::Justification::topLeft,
                3);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8);
            area.removeFromTop(52);
            area.removeFromTop(6);
            selector->setBounds(area);
        }

    private:
        std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
    };

    void show(juce::AudioDeviceManager& deviceManager)
    {
        auto content = std::make_unique<AudioSettingsContent>(deviceManager);

        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned(content.release());
        options.dialogTitle = utf8Text("オーディオ設定");
        options.dialogBackgroundColour = juce::Colour(0xff2b2b2b);
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = true;

        options.launchAsync();
    }
}
