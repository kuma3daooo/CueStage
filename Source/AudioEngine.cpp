#include "AudioEngine.h"
#include "Utf8Text.h"

AudioEngine::AudioEngine(juce::AudioFormatManager& formatManagerToUse)
    : formatManager(formatManagerToUse),
      readAheadThread("CueStage Audio Read-Ahead")
{
    auto initErrorMessage = deviceManager.initialiseWithDefaultDevices(0, 2);

    if (initErrorMessage.isNotEmpty())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::AudioEngine: オーディオデバイスの初期化に失敗しました。")
            + " errorMessage=" + initErrorMessage);
    }

    readAheadThread.startThread();

    audioSourcePlayer.setSource(&mixer);
    deviceManager.addAudioCallback(&audioSourcePlayer);

    // 再生が終わったキューを定期的に片付けるためのタイマー(1秒間に10回)
    startTimerHz(10);
}

AudioEngine::~AudioEngine()
{
    stopTimer();
    stopAll(false);

    deviceManager.removeAudioCallback(&audioSourcePlayer);
    audioSourcePlayer.setSource(nullptr);

    {
        const juce::ScopedLock lock(voicesLock);
        for (auto* voice : activeVoices)
            mixer.removeInputSource(voice);

        activeVoices.clear();
    }

    readAheadThread.stopThread(2000);
}

bool AudioEngine::playCue(const Cue& cue)
{
    // オーディオファイル未設定のキューは「待機キュー」として扱い、
    // 指定秒数だけ再生中の状態を維持したあと自然終了させる
    if (cue.audioFile == juce::File())
    {
        const juce::ScopedLock lock(voicesLock);
        pendingWaits.add({ cue.id,
                           juce::Time::getMillisecondCounterHiRes()
                               + juce::jmax(0.0, cue.waitSeconds) * 1000.0 });
        return true;
    }

    auto newVoice = std::make_unique<CuePlaybackVoice>(cue, formatManager, readAheadThread);

    if (!newVoice->isValid())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::playCue: キューの再生に失敗しました(ファイルを読み込めません)。")
            + " cueId=" + cue.id +
            ", cueName=" + cue.name +
            ", filePath=" + cue.audioFile.getFullPathName());
        return false;
    }

    auto* voicePointer = newVoice.get();

    {
        const juce::ScopedLock lock(voicesLock);
        activeVoices.add(newVoice.release());
    }

    // addInputSourceを呼ぶとmixer側の現在のサンプルレートでprepareToPlayが自動的に呼ばれる
    mixer.addInputSource(voicePointer, false);
    voicePointer->start();
    return true;
}

void AudioEngine::stopCue(const juce::String& cueId, bool useFadeOut)
{
    const juce::ScopedLock lock(voicesLock);

    for (auto* voice : activeVoices)
    {
        if (voice->getCueId() == cueId)
            voice->fadeOutAndStop(useFadeOut ? voice->getFadeOutSeconds() : 0.0);
    }

    // 停止操作なので、該当する待機キューは終了通知を出さずに取り消す
    for (int index = pendingWaits.size(); --index >= 0;)
        if (pendingWaits.getReference(index).cueId == cueId)
            pendingWaits.remove(index);
}

void AudioEngine::stopAll(bool useFadeOut)
{
    const juce::ScopedLock lock(voicesLock);

    for (auto* voice : activeVoices)
        voice->fadeOutAndStop(useFadeOut ? voice->getFadeOutSeconds() : 0.0);

    pendingWaits.clear();
}

bool AudioEngine::isCuePlaying(const juce::String& cueId) const
{
    const juce::ScopedLock lock(voicesLock);

    for (auto* voice : activeVoices)
        if (voice->getCueId() == cueId && !voice->hasFinishedPlaying())
            return true;

    for (auto& wait : pendingWaits)
        if (wait.cueId == cueId)
            return true;

    return false;
}

void AudioEngine::timerCallback()
{
    juce::StringArray naturallyFinishedCueIds;

    {
        const juce::ScopedLock lock(voicesLock);

        for (int index = activeVoices.size(); --index >= 0;)
        {
            auto* voice = activeVoices.getUnchecked(index);

            if (voice->hasFinishedPlaying())
            {
                if (!voice->wasStoppedManually())
                    naturallyFinishedCueIds.add(voice->getCueId());

                mixer.removeInputSource(voice);
                activeVoices.remove(index);
            }
        }

        auto nowMs = juce::Time::getMillisecondCounterHiRes();

        for (int index = pendingWaits.size(); --index >= 0;)
        {
            if (nowMs >= pendingWaits.getReference(index).endTimeMs)
            {
                naturallyFinishedCueIds.add(pendingWaits.getReference(index).cueId);
                pendingWaits.remove(index);
            }
        }
    }

    // コールバック内から再度playCue等が呼ばれる可能性があるため、ロック解放後に通知する
    for (auto& cueId : naturallyFinishedCueIds)
        if (onCueFinished != nullptr)
            onCueFinished(cueId);
}
