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
                        juce::Label& fadeInLabelToUse,
                        juce::Slider& fadeInSliderToUse,
                        juce::Label& fadeOutLabelToUse,
                        juce::Slider& fadeOutSliderToUse,
                        juce::TextButton& applyFadeButtonToUse,
                        juce::TextButton& interruptSettingsButtonToUse,
                        juce::TextButton& keyMappingsButtonToUse)
            : outputPairLabel(outputPairLabelToUse),
              outputPairCombo(outputPairComboToUse),
              audioDeviceButton(audioDeviceButtonToUse),
              fadeInLabel(fadeInLabelToUse),
              fadeInSlider(fadeInSliderToUse),
              fadeOutLabel(fadeOutLabelToUse),
              fadeOutSlider(fadeOutSliderToUse),
              applyFadeButton(applyFadeButtonToUse),
              interruptSettingsButton(interruptSettingsButtonToUse),
              keyMappingsButton(keyMappingsButtonToUse)
        {
            configureHeading(outputHeading, utf8Text("出力"));
            configureHeading(fadeHeading, utf8Text("フェード"));
            configureHeading(otherHeading, utf8Text("その他"));

            addAndMakeVisible(outputHeading);
            addAndMakeVisible(outputPairLabel);
            addAndMakeVisible(outputPairCombo);
            addAndMakeVisible(audioDeviceButton);
            addAndMakeVisible(fadeHeading);
            addAndMakeVisible(fadeInLabel);
            addAndMakeVisible(fadeInSlider);
            addAndMakeVisible(fadeOutLabel);
            addAndMakeVisible(fadeOutSlider);
            addAndMakeVisible(applyFadeButton);
            addAndMakeVisible(otherHeading);
            addAndMakeVisible(interruptSettingsButton);
            addAndMakeVisible(keyMappingsButton);

            setSize(560, 500);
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
        juce::Label& fadeInLabel;
        juce::Slider& fadeInSlider;
        juce::Label& fadeOutLabel;
        juce::Slider& fadeOutSlider;
        juce::TextButton& applyFadeButton;
        juce::TextButton& interruptSettingsButton;
        juce::TextButton& keyMappingsButton;

        juce::Label outputHeading;
        juce::Label fadeHeading;
        juce::Label otherHeading;
        juce::Rectangle<int> outputHintArea;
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
            setResizeLimits(480, 460, 900, 800);
        }

        void closeButtonPressed() override
        {
            setVisible(false);
        }
    };

    std::unique_ptr<juce::DialogWindow> create(juce::Label& outputPairLabel,
                                                juce::ComboBox& outputPairCombo,
                                                juce::TextButton& audioDeviceButton,
                                                juce::Label& fadeInLabel,
                                                juce::Slider& fadeInSlider,
                                                juce::Label& fadeOutLabel,
                                                juce::Slider& fadeOutSlider,
                                                juce::TextButton& applyFadeButton,
                                                juce::TextButton& interruptSettingsButton,
                                                juce::TextButton& keyMappingsButton)
    {
        auto content = std::make_unique<SettingsContent>(
            outputPairLabel,
            outputPairCombo,
            audioDeviceButton,
            fadeInLabel,
            fadeInSlider,
            fadeOutLabel,
            fadeOutSlider,
            applyFadeButton,
            interruptSettingsButton,
            keyMappingsButton);

        auto window = std::make_unique<SettingsWindow>();
        window->setContentOwned(content.release(), true);
        return window;
    }
}
