#pragma once

#include <JuceHeader.h>

// 選択中のキューのオーディオファイルの波形を表示するコンポーネント
class WaveformDisplay : public juce::Component,
                         private juce::ChangeListener
{
public:
    explicit WaveformDisplay(juce::AudioFormatManager& formatManagerToUse);
    ~WaveformDisplay() override;

    void setAudioFile(const juce::File& file);

    void paint(juce::Graphics& g) override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    juce::AudioThumbnailCache thumbnailCache;
    juce::AudioThumbnail thumbnail;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformDisplay)
};
