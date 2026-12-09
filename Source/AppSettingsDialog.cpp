#include "AppSettingsDialog.h"
#include "Utf8Text.h"

namespace AppSettingsDialog
{
    class SettingsContent : public juce::Component
    {
    public:
        SettingsContent(juce::Label& outputPairLabelToUse,
                        juce::ComboBox& outputPairComboToUse,
                        juce::TextButton& audioDeviceButtonToUse,
                        juce::ToggleButton& autoVolumeToggleToUse,
                        juce::Label& autoVolumeTargetLabelToUse,
                        juce::Slider& autoVolumeTargetSliderToUse,
                        juce::Label& fadeInLabelToUse,
                        juce::Slider& fadeInSliderToUse,
                        juce::Label& fadeOutLabelToUse,
                        juce::Slider& fadeOutSliderToUse,
                        juce::TextButton& applyFadeButtonToUse,
                        juce::TextButton& interruptSettingsButtonToUse,
                        juce::TextButton& keyMappingsButtonToUse,
                        juce::TextButton& networkSyncSettingsButtonToUse)
            : outputPairLabel(outputPairLabelToUse),
              outputPairCombo(outputPairComboToUse),
              audioDeviceButton(audioDeviceButtonToUse),
              autoVolumeToggle(autoVolumeToggleToUse),
              autoVolumeTargetLabel(autoVolumeTargetLabelToUse),
              autoVolumeTargetSlider(autoVolumeTargetSliderToUse),
              fadeInLabel(fadeInLabelToUse),
              fadeInSlider(fadeInSliderToUse),
              fadeOutLabel(fadeOutLabelToUse),
              fadeOutSlider(fadeOutSliderToUse),
              applyFadeButton(applyFadeButtonToUse),
              interruptSettingsButton(interruptSettingsButtonToUse),
              keyMappingsButton(keyMappingsButtonToUse),
              networkSyncSettingsButton(networkSyncSettingsButtonToUse)
        {
            configureHeading(outputHeading, utf8Text("出力"));
            configureHeading(autoVolumeHeading, utf8Text("自動音量揃え"));
            configureHeading(fadeHeading, utf8Text("フェード"));
            configureHeading(otherHeading, utf8Text("その他"));

            addAndMakeVisible(outputHeading);
            addAndMakeVisible(outputPairLabel);
            addAndMakeVisible(outputPairCombo);
            addAndMakeVisible(audioDeviceButton);
            addAndMakeVisible(autoVolumeHeading);
            addAndMakeVisible(autoVolumeToggle);
            addAndMakeVisible(autoVolumeTargetLabel);
            addAndMakeVisible(autoVolumeTargetSlider);
            addAndMakeVisible(fadeHeading);
            addAndMakeVisible(fadeInLabel);
            addAndMakeVisible(fadeInSlider);
            addAndMakeVisible(fadeOutLabel);
            addAndMakeVisible(fadeOutSlider);
            addAndMakeVisible(applyFadeButton);
            addAndMakeVisible(otherHeading);
            addAndMakeVisible(interruptSettingsButton);
            addAndMakeVisible(keyMappingsButton);
            addAndMakeVisible(networkSyncSettingsButton);

            setSize(580, 680);
        }

        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colours::white);
            g.setFont(juce::FontOptions(14.0f));
            g.drawFittedText(
                utf8Text("再生に使うステレオペアです。ReaperがCH5-6のときはCH3-4を選びます。デバイスの変更は「オーディオデバイス」から行います。"),
                outputHintArea,
                juce::Justification::topLeft,
                3);
            g.drawFittedText(
                utf8Text("各ファイルの聴感上の音量(LUFS)をバックグラウンドで解析し、目標音量に自動で揃えて再生します。音割れを防ぐためピークは -1.0 dBFS 以下に制限されます。各キューのゲインは揃えた状態からの微調整として使えます。"),
                autoVolumeHintArea,
                juce::Justification::topLeft,
                4);
            g.drawFittedText(
                utf8Text("フェードインとフェードアウトのボタンは、この秒数で音量を変えます。全キューに適用は、各キューに保存されているフェード秒をこの値へ書き換えます。適用後も、キューごとに変更できます。"),
                fadeHintArea,
                juce::Justification::topLeft,
                4);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(16);

            outputHeading.setBounds(area.removeFromTop(26));
            outputHintArea = area.removeFromTop(48);
            area.removeFromTop(6);
            auto outputRow = area.removeFromTop(32);
            outputPairLabel.setBounds(outputRow.removeFromLeft(48));
            outputPairCombo.setBounds(outputRow);
            area.removeFromTop(8);
            audioDeviceButton.setBounds(area.removeFromTop(32).removeFromLeft(180));

            area.removeFromTop(18);
            autoVolumeHeading.setBounds(area.removeFromTop(26));
            autoVolumeHintArea = area.removeFromTop(64);
            area.removeFromTop(6);
            autoVolumeToggle.setBounds(area.removeFromTop(28));
            area.removeFromTop(6);
            auto targetRow = area.removeFromTop(32);
            autoVolumeTargetLabel.setBounds(targetRow.removeFromLeft(88));
            autoVolumeTargetSlider.setBounds(targetRow);

            area.removeFromTop(18);
            fadeHeading.setBounds(area.removeFromTop(26));
            fadeHintArea = area.removeFromTop(64);
            area.removeFromTop(6);
            auto fadeInRow = area.removeFromTop(32);
            fadeInLabel.setBounds(fadeInRow.removeFromLeft(64));
            fadeInSlider.setBounds(fadeInRow);
            area.removeFromTop(6);
            auto fadeOutRow = area.removeFromTop(32);
            fadeOutLabel.setBounds(fadeOutRow.removeFromLeft(64));
            fadeOutSlider.setBounds(fadeOutRow);
            area.removeFromTop(8);
            applyFadeButton.setBounds(area.removeFromTop(32).removeFromLeft(160));

            area.removeFromTop(18);
            otherHeading.setBounds(area.removeFromTop(26));
            area.removeFromTop(6);
            auto otherRow = area.removeFromTop(32);
            interruptSettingsButton.setBounds(otherRow.removeFromLeft(140));
            otherRow.removeFromLeft(8);
            keyMappingsButton.setBounds(otherRow.removeFromLeft(140));
            otherRow.removeFromLeft(8);
            networkSyncSettingsButton.setBounds(otherRow.removeFromLeft(150));
        }

    private:
        static void configureHeading(juce::Label& label, const juce::String& text)
        {
            label.setText(text, juce::dontSendNotification);
            label.setFont(juce::FontOptions(18.0f));
            label.setColour(juce::Label::textColourId, juce::Colours::white);
            label.setJustificationType(juce::Justification::centredLeft);
        }

        juce::Label& outputPairLabel;
        juce::ComboBox& outputPairCombo;
        juce::TextButton& audioDeviceButton;
        juce::ToggleButton& autoVolumeToggle;
        juce::Label& autoVolumeTargetLabel;
        juce::Slider& autoVolumeTargetSlider;
        juce::Label& fadeInLabel;
        juce::Slider& fadeInSlider;
        juce::Label& fadeOutLabel;
        juce::Slider& fadeOutSlider;
        juce::TextButton& applyFadeButton;
        juce::TextButton& interruptSettingsButton;
        juce::TextButton& keyMappingsButton;
        juce::TextButton& networkSyncSettingsButton;

        juce::Label outputHeading;
        juce::Label autoVolumeHeading;
        juce::Label fadeHeading;
        juce::Label otherHeading;
        juce::Rectangle<int> outputHintArea;
        juce::Rectangle<int> autoVolumeHintArea;
        juce::Rectangle<int> fadeHintArea;
    };

    class SettingsWindow : public juce::DialogWindow
    {
    public:
        SettingsWindow()
            : juce::DialogWindow(utf8Text("設定"), juce::Colour(0xff2b2b2b), true)
        {
            setUsingNativeTitleBar(true);
            setResizable(true, false);
            setResizeLimits(500, 620, 900, 900);
        }

        void closeButtonPressed() override
        {
            setVisible(false);
        }
    };

    std::unique_ptr<juce::DialogWindow> create(juce::Label& outputPairLabel,
                                                juce::ComboBox& outputPairCombo,
                                                juce::TextButton& audioDeviceButton,
                                                juce::ToggleButton& autoVolumeToggle,
                                                juce::Label& autoVolumeTargetLabel,
                                                juce::Slider& autoVolumeTargetSlider,
                                                juce::Label& fadeInLabel,
                                                juce::Slider& fadeInSlider,
                                                juce::Label& fadeOutLabel,
                                                juce::Slider& fadeOutSlider,
                                                juce::TextButton& applyFadeButton,
                                                juce::TextButton& interruptSettingsButton,
                                                juce::TextButton& keyMappingsButton,
                                                juce::TextButton& networkSyncSettingsButton)
    {
        auto content = std::make_unique<SettingsContent>(
            outputPairLabel,
            outputPairCombo,
            audioDeviceButton,
            autoVolumeToggle,
            autoVolumeTargetLabel,
            autoVolumeTargetSlider,
            fadeInLabel,
            fadeInSlider,
            fadeOutLabel,
            fadeOutSlider,
            applyFadeButton,
            interruptSettingsButton,
            keyMappingsButton,
            networkSyncSettingsButton);

        auto window = std::make_unique<SettingsWindow>();
        window->setContentOwned(content.release(), true);
        return window;
    }
}
