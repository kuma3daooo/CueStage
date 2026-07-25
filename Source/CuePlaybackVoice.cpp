#include "CuePlaybackVoice.h"
#include "Utf8Text.h"

CuePlaybackVoice::CuePlaybackVoice(const Cue& cueToPlay, juce::AudioFormatManager& formatManagerToUse,
                                    juce::TimeSliceThread& readAheadThreadToUse)
    : cueId(cueToPlay.id),
      cueName(cueToPlay.name),
      fadeInSeconds(cueToPlay.fadeInSeconds),
      fadeOutSeconds(cueToPlay.fadeOutSeconds),
      loopEnabled(cueToPlay.loopEnabled),
      targetGain(juce::Decibels::decibelsToGain(static_cast<float>(cueToPlay.gainDecibels)))
{
    if (auto* reader = formatManagerToUse.createReaderFor(cueToPlay.audioFile))
    {
        readerSource = std::make_unique<juce::AudioFormatReaderSource>(reader, true);
        readerSource->setLooping(loopEnabled);

        // 先読み用バッファを設け、ファイル読み込み(特にMP3/M4Aなど圧縮音声のデコード)を
        // リアルタイムのオーディオコールバックスレッドではなく専用スレッドで行う
        constexpr int readAheadBufferSizeInSamples = 32768;
        transportSource.setSource(readerSource.get(), readAheadBufferSizeInSamples, &readAheadThreadToUse, reader->sampleRate);
    }
    else
    {
        juce::Logger::writeToLog(
            utf8Text("CuePlaybackVoice::CuePlaybackVoice: オーディオファイルの読み込みに失敗しました。")
            + " cueId=" + cueId +
            ", cueName=" + cueName +
            ", filePath=" + cueToPlay.audioFile.getFullPathName());
    }
}

CuePlaybackVoice::~CuePlaybackVoice()
{
    transportSource.setSource(nullptr);
}

bool CuePlaybackVoice::isValid() const
{
    return readerSource != nullptr;
}

void CuePlaybackVoice::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    currentSampleRate = sampleRate;
    transportSource.prepareToPlay(samplesPerBlockExpected, sampleRate);
    gainSmoother.reset(sampleRate, 0.0);
    gainSmoother.setCurrentAndTargetValue(0.0f);
}

void CuePlaybackVoice::releaseResources()
{
    transportSource.releaseResources();
}

void CuePlaybackVoice::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    transportSource.getNextAudioBlock(bufferToFill);

    if (bufferToFill.buffer != nullptr)
    {
        juce::AudioBuffer<float> subBuffer(
            bufferToFill.buffer->getArrayOfWritePointers(),
            bufferToFill.buffer->getNumChannels(),
            bufferToFill.startSample,
            bufferToFill.numSamples);

        applyGainToBuffer(subBuffer);
    }

    if (isFadingOutToStop && !gainSmoother.isSmoothing() && gainSmoother.getCurrentValue() <= 0.0001f)
    {
        transportSource.stop();
        isFadingOutToStop = false;
        finished = true;
    }

    if (!loopEnabled && !finished && transportSource.getLengthInSeconds() > 0.0
        && transportSource.getCurrentPosition() >= transportSource.getLengthInSeconds() - 0.001)
    {
        transportSource.stop();
        finished = true;
    }
}

void CuePlaybackVoice::applyGainToBuffer(juce::AudioBuffer<float>& buffer)
{
    if (gainSmoother.isSmoothing())
    {
        for (int sampleIndex = 0; sampleIndex < buffer.getNumSamples(); ++sampleIndex)
        {
            auto gain = gainSmoother.getNextValue();

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.getWritePointer(channel)[sampleIndex] *= gain;
        }
    }
    else
    {
        buffer.applyGain(gainSmoother.getCurrentValue());
    }
}

void CuePlaybackVoice::start()
{
    if (!isValid())
    {
        juce::Logger::writeToLog(
            utf8Text("CuePlaybackVoice::start: 無効な状態のキューを再生しようとしました。")
            + " cueId=" + cueId + ", cueName=" + cueName);
        return;
    }

    transportSource.setPosition(0.0);

    if (fadeInSeconds > 0.0)
    {
        gainSmoother.setCurrentAndTargetValue(0.0f);
        gainSmoother.reset(currentSampleRate, fadeInSeconds);
        gainSmoother.setTargetValue(targetGain);
    }
    else
    {
        gainSmoother.setCurrentAndTargetValue(targetGain);
    }

    finished = false;
    isFadingOutToStop = false;
    stoppedManually = false;
    transportSource.start();
}

void CuePlaybackVoice::fadeOutAndStop(double fadeSeconds)
{
    stoppedManually = true;

    if (fadeSeconds <= 0.0)
    {
        transportSource.stop();
        isFadingOutToStop = false;
        finished = true;
        return;
    }

    isFadingOutToStop = true;
    gainSmoother.reset(currentSampleRate, fadeSeconds);
    gainSmoother.setTargetValue(0.0f);
}

bool CuePlaybackVoice::hasFinishedPlaying() const
{
    return finished;
}
