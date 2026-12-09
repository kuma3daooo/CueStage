#pragma once

#include <JuceHeader.h>

// 出力、自動音量揃え、フェード秒、割り込み、ショートカットをまとめた設定ウィンドウ。
namespace AppSettingsDialog
{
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
                                                juce::TextButton& networkSyncSettingsButton);
}
