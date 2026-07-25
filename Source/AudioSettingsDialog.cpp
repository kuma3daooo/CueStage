#include "AudioSettingsDialog.h"
#include "Utf8Text.h"

namespace AudioSettingsDialog
{
    void show(juce::AudioDeviceManager& deviceManager)
    {
        auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
            deviceManager,
            0, 0,      // 入力チャンネル数(最小・最大) - 本アプリでは録音は使わない
            0, 2,      // 出力チャンネル数(最小・最大)
            false,     // showMidiInputOptions
            false,     // showMidiOutputSelector
            true,      // showChannelsAsStereoPairs
            false);    // hideAdvancedOptionsWithButton

        selector->setSize(500, 450);

        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned(selector.release());
        options.dialogTitle = utf8Text("オーディオ設定");
        options.dialogBackgroundColour = juce::Colour(0xff2b2b2b);
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = true;

        options.launchAsync();
    }
}
