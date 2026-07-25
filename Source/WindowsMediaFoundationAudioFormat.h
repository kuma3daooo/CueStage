#pragma once

#include <JuceHeader.h>

#if JUCE_WINDOWS

// 標準のJUCEはWindows上でM4A/MP4/AAC形式のデコードに対応していないため、
// Windows Media Foundation(OS標準のメディア基盤)のAPIを直接呼び出して
// これらの形式を読み込めるようにするAudioFormat実装。
// (MP3についてはJUCE組み込みのMP3AudioFormatを使うため、このクラスの対象外)
class WindowsMediaFoundationAudioFormat : public juce::AudioFormat
{
public:
    WindowsMediaFoundationAudioFormat();
    ~WindowsMediaFoundationAudioFormat() override;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WindowsMediaFoundationAudioFormat)
};

#endif
