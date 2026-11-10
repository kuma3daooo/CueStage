#pragma once

#include <JuceHeader.h>

// .opus (Ogg Opus) を libopusfile で読む AudioFormat。
// デコード結果は Opus の仕様どおり 48 kHz の PCM になる。
class OpusAudioFormat : public juce::AudioFormat
{
public:
    OpusAudioFormat();
    ~OpusAudioFormat() override;

    juce::Array<int> getPossibleSampleRates() override;
    juce::Array<int> getPossibleBitDepths() override;
    bool canDoStereo() override;
    bool canDoMono() override;
    bool isCompressed() override;

    juce::AudioFormatReader* createReaderFor(juce::InputStream* sourceStream,
                                              bool deleteStreamIfOpeningFails) override;

    std::unique_ptr<juce::AudioFormatWriter> createWriterFor(
        std::unique_ptr<juce::OutputStream>& streamToWriteTo,
        const juce::AudioFormatWriterOptions& options) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpusAudioFormat)
};
