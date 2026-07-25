#pragma once

#include <JuceHeader.h>

// オーディオデバイス(ASIO/WASAPI等)の選択画面を表示するためのユーティリティ
namespace AudioSettingsDialog
{
    void show(juce::AudioDeviceManager& deviceManager);
}
