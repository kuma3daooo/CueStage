#include "CuePlaybackVoice.h"
#include "Utf8Text.h"

CuePlaybackVoice::CuePlaybackVoice(const Cue& cueToPlay, juce::AudioFormatManager& formatManagerToUse,
                                    juce::TimeSliceThread& readAheadThreadToUse,
                                    double autoGainDecibelsToUse)
    : cueId(cueToPlay.id),
      cueName(cueToPlay.name),
      audioFile(cueToPlay.audioFile),
      fadeInSeconds(cueToPlay.fadeInSeconds),
      fadeOutSeconds(cueToPlay.fadeOutSeconds),
      loopEnabled(cueToPlay.loopEnabled),
      cueGainDecibels(cueToPlay.gainDecibels),
      autoGainDecibels(autoGainDecibelsToUse),
      targetGain(juce::Decibels::decibelsToGain(static_cast<float>(cueToPlay.gainDecibels + autoGainDecibelsToUse)))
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
    transportSource.prepareToPlay(samplesPerBlockExpected, sampleRate);

    const juce::SpinLock::ScopedLockType lock(gainLock);
    currentSampleRate = sampleRate;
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

    bool shouldStopAfterFadeOut = false;

    {
        const juce::SpinLock::ScopedLockType lock(gainLock);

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
            isFadingOutToStop = false;
            finished = true;
            shouldStopAfterFadeOut = true;
        }
    }

    if (shouldStopAfterFadeOut)
        transportSource.stop();

    if (!loopEnabled && !hasFinishedPlaying() && transportSource.getLengthInSeconds() > 0.0
        && transportSource.getCurrentPosition() >= transportSource.getLengthInSeconds() - 0.001)
    {
        transportSource.stop();
        const juce::SpinLock::ScopedLockType lock(gainLock);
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

double CuePlaybackVoice::getCurrentPositionSeconds() const
{
    if (!isValid())
        return 0.0;

    return transportSource.getCurrentPosition();
}

double CuePlaybackVoice::getLengthInSeconds() const
{
    if (!isValid())
        return 0.0;

    return transportSource.getLengthInSeconds();
}

void CuePlaybackVoice::fadeInFromCurrentGain(double fadeSeconds)
{
    float desiredTarget = 0.0f;
    {
        const juce::SpinLock::ScopedLockType lock(gainLock);
        desiredTarget = targetGain;
    }

    beginGainRamp(desiredTarget, fadeSeconds, false);
}

void CuePlaybackVoice::setFadeDurations(double newFadeInSeconds, double newFadeOutSeconds)
{
    fadeInSeconds = juce::jmax(0.0, newFadeInSeconds);
    fadeOutSeconds = juce::jmax(0.0, newFadeOutSeconds);
}

void CuePlaybackVoice::setGainDecibels(double newCueGainDecibels, double newAutoGainDecibels, double rampSeconds)
{
    const juce::SpinLock::ScopedLockType lock(gainLock);
    cueGainDecibels = newCueGainDecibels;
    autoGainDecibels = newAutoGainDecibels;
    updateTargetGainLocked(rampSeconds);
}

void CuePlaybackVoice::setAutoGainDecibels(double newAutoGainDecibels, double rampSeconds)
{
    const juce::SpinLock::ScopedLockType lock(gainLock);
    autoGainDecibels = newAutoGainDecibels;
    updateTargetGainLocked(rampSeconds);
}

void CuePlaybackVoice::updateTargetGainLocked(double rampSeconds)
{
    auto newTargetGain = juce::Decibels::decibelsToGain(static_cast<float>(cueGainDecibels + autoGainDecibels));
    if (juce::approximatelyEqual(targetGain, newTargetGain))
        return;

    targetGain = newTargetGain;

    if (isFadingOutToStop || finished)
        return;

    if (gainSmoother.isSmoothing())
    {
        // フェードイン進行中は現在の到達目標だけ差し替える
        gainSmoother.setTargetValue(targetGain);
        return;
    }

    auto currentGain = gainSmoother.getCurrentValue();
    if (rampSeconds > 0.0)
    {
        auto rampSteps = juce::jmax(1, static_cast<int>(std::floor(rampSeconds * juce::jmax(1.0, currentSampleRate))));
        gainSmoother.reset(rampSteps);
        gainSmoother.setCurrentAndTargetValue(currentGain);
        gainSmoother.setTargetValue(targetGain);
    }
    else
    {
        gainSmoother.setCurrentAndTargetValue(targetGain);
    }
}

void CuePlaybackVoice::beginGainRamp(float newTargetGain, double fadeSeconds, bool stopWhenSilent)
{
    bool shouldStopImmediately = false;

    {
        const juce::SpinLock::ScopedLockType lock(gainLock);

        if (stopWhenSilent)
            stoppedManually = true;
        else
        {
            stoppedManually = false;
            finished = false;
        }

        if (fadeSeconds <= 0.0)
        {
            gainSmoother.setCurrentAndTargetValue(newTargetGain);
            isFadingOutToStop = false;

            if (stopWhenSilent)
            {
                finished = true;
                shouldStopImmediately = true;
            }
        }
        else
        {
            auto currentGain = gainSmoother.getCurrentValue();
            auto rampSteps = juce::jmax(1, (int) std::floor(fadeSeconds * juce::jmax(1.0, currentSampleRate)));
            gainSmoother.reset(rampSteps);
            gainSmoother.setCurrentAndTargetValue(currentGain);

            if (juce::approximatelyEqual(currentGain, newTargetGain))
            {
                isFadingOutToStop = false;

                if (stopWhenSilent)
                {
                    finished = true;
                    shouldStopImmediately = true;
                }
            }
            else
            {
                gainSmoother.setTargetValue(newTargetGain);
                isFadingOutToStop = stopWhenSilent;
            }
        }
    }

    if (shouldStopImmediately)
        transportSource.stop();
}

void CuePlaybackVoice::start(double startPositionSeconds, double fadeInOverrideSeconds)
{
    if (!isValid())
    {
        juce::Logger::writeToLog(
            utf8Text("CuePlaybackVoice::start: 無効な状態のキューを再生しようとしました。")
            + " cueId=" + cueId
            + ", cueName=" + cueName
            + ", startPositionSeconds=" + juce::String(startPositionSeconds, 3));
        return;
    }

    auto lengthSeconds = transportSource.getLengthInSeconds();
    if (lengthSeconds > 0.0)
        startPositionSeconds = juce::jlimit(0.0, lengthSeconds, startPositionSeconds);
    else
        startPositionSeconds = 0.0;

    transportSource.setPosition(startPositionSeconds);

    auto fadeSeconds = fadeInOverrideSeconds >= 0.0 ? fadeInOverrideSeconds : fadeInSeconds;

    {
        const juce::SpinLock::ScopedLockType lock(gainLock);

        if (fadeSeconds > 0.0)
        {
            gainSmoother.setCurrentAndTargetValue(0.0f);
            gainSmoother.reset(currentSampleRate, fadeSeconds);
            gainSmoother.setTargetValue(targetGain);
        }
        else
        {
            gainSmoother.setCurrentAndTargetValue(targetGain);
        }

        finished = false;
        isFadingOutToStop = false;
        stoppedManually = false;
    }

    transportSource.start();
}

void CuePlaybackVoice::fadeOutAndStop(double fadeSeconds)
{
    beginGainRamp(0.0f, fadeSeconds, true);
}

bool CuePlaybackVoice::hasFinishedPlaying() const
{
    const juce::SpinLock::ScopedLockType lock(gainLock);
    return finished;
}
