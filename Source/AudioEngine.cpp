#include "AudioEngine.h"
#include "Utf8Text.h"

AudioEngine::AudioEngine(juce::AudioFormatManager& formatManagerToUse)
    : formatManager(formatManagerToUse),
      readAheadThread("CueStage Audio Read-Ahead")
{
    initialiseAudioDevice();
    loadMasterVolumeSettings();
    loadAutoVolumeSettings();

    readAheadThread.startThread();

    audioSourcePlayer.setSource(&mixer);
    applyMasterGainToPlayer();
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

juce::File AudioEngine::getDeviceStateFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("CueStage")
        .getChildFile("audioDeviceState.xml");
}

juce::File AudioEngine::getMasterVolumeSettingsFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("CueStage")
        .getChildFile("masterVolume.xml");
}

juce::File AudioEngine::getAutoVolumeSettingsFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("CueStage")
        .getChildFile("autoVolume.xml");
}

void AudioEngine::applyMasterGainToPlayer()
{
    auto gain = masterMuted ? 0.0f
                            : static_cast<float>(juce::jlimit(0.0, 100.0, masterVolumePercent) / 100.0);
    audioSourcePlayer.setGain(gain);
}

void AudioEngine::setMasterVolumePercent(double percent)
{
    masterVolumePercent = juce::jlimit(0.0, 100.0, percent);
    applyMasterGainToPlayer();
}

double AudioEngine::getMasterVolumePercent() const
{
    return masterVolumePercent;
}

void AudioEngine::setMasterMuted(bool shouldMute)
{
    masterMuted = shouldMute;
    applyMasterGainToPlayer();
}

bool AudioEngine::isMasterMuted() const
{
    return masterMuted;
}

void AudioEngine::loadMasterVolumeSettings()
{
    auto file = getMasterVolumeSettingsFile();

    if (!file.existsAsFile())
        return;

    if (auto xml = juce::parseXML(file))
    {
        if (!xml->hasTagName("MASTERVOLUME"))
        {
            juce::Logger::writeToLog(
                utf8Text("AudioEngine::loadMasterVolumeSettings: 想定外のXMLタグです。tag=")
                + xml->getTagName()
                + ", filePath=" + file.getFullPathName());
            return;
        }

        masterVolumePercent = juce::jlimit(
            0.0,
            100.0,
            xml->getDoubleAttribute("percent", masterVolumePercent));
        masterMuted = xml->getBoolAttribute("muted", masterMuted);
        applyMasterGainToPlayer();
        return;
    }

    juce::Logger::writeToLog(
        utf8Text("AudioEngine::loadMasterVolumeSettings: マスターボリューム設定の読み込みに失敗しました。filePath=")
        + file.getFullPathName());
}

void AudioEngine::saveMasterVolumeSettings() const
{
    auto file = getMasterVolumeSettingsFile();
    auto parent = file.getParentDirectory();

    if (!parent.createDirectory())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::saveMasterVolumeSettings: 設定フォルダを作成できません。directory=")
            + parent.getFullPathName());
        return;
    }

    juce::XmlElement xml("MASTERVOLUME");
    xml.setAttribute("percent", masterVolumePercent);
    xml.setAttribute("muted", masterMuted);

    if (!xml.writeTo(file))
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::saveMasterVolumeSettings: マスターボリューム設定の保存に失敗しました。")
            + " filePath=" + file.getFullPathName()
            + ", percent=" + juce::String(masterVolumePercent, 1)
            + ", muted=" + juce::String(masterMuted ? "true" : "false"));
    }
}

void AudioEngine::setAutoVolumeEnabled(bool shouldEnable)
{
    autoVolumeEnabled = shouldEnable;
}

bool AudioEngine::isAutoVolumeEnabled() const
{
    return autoVolumeEnabled;
}

void AudioEngine::setAutoVolumeTargetLufs(double targetLufs)
{
    autoVolumeTargetLufs = juce::jlimit(LoudnessAnalyzer::minTargetLufs,
                                        LoudnessAnalyzer::maxTargetLufs,
                                        targetLufs);
}

double AudioEngine::getAutoVolumeTargetLufs() const
{
    return autoVolumeTargetLufs;
}

void AudioEngine::loadAutoVolumeSettings()
{
    auto file = getAutoVolumeSettingsFile();

    if (!file.existsAsFile())
        return;

    if (auto xml = juce::parseXML(file))
    {
        if (!xml->hasTagName("AUTOVOLUME"))
        {
            juce::Logger::writeToLog(
                utf8Text("AudioEngine::loadAutoVolumeSettings: 想定外のXMLタグです。tag=")
                + xml->getTagName()
                + ", filePath=" + file.getFullPathName());
            return;
        }

        autoVolumeEnabled = xml->getBoolAttribute("enabled", autoVolumeEnabled);
        autoVolumeTargetLufs = juce::jlimit(
            LoudnessAnalyzer::minTargetLufs,
            LoudnessAnalyzer::maxTargetLufs,
            xml->getDoubleAttribute("targetLufs", autoVolumeTargetLufs));
        return;
    }

    juce::Logger::writeToLog(
        utf8Text("AudioEngine::loadAutoVolumeSettings: 自動音量揃え設定の読み込みに失敗しました。filePath=")
        + file.getFullPathName());
}

void AudioEngine::saveAutoVolumeSettings() const
{
    auto file = getAutoVolumeSettingsFile();
    auto parent = file.getParentDirectory();

    if (!parent.createDirectory())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::saveAutoVolumeSettings: 設定フォルダを作成できません。directory=")
            + parent.getFullPathName());
        return;
    }

    juce::XmlElement xml("AUTOVOLUME");
    xml.setAttribute("enabled", autoVolumeEnabled);
    xml.setAttribute("targetLufs", autoVolumeTargetLufs);

    if (!xml.writeTo(file))
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::saveAutoVolumeSettings: 自動音量揃え設定の保存に失敗しました。")
            + " filePath=" + file.getFullPathName()
            + ", enabled=" + juce::String(autoVolumeEnabled ? "true" : "false")
            + ", targetLufs=" + juce::String(autoVolumeTargetLufs, 1));
    }
}

void AudioEngine::initialiseAudioDevice()
{
    auto stateFile = getDeviceStateFile();
    std::unique_ptr<juce::XmlElement> savedState;

    if (stateFile.existsAsFile())
        savedState = juce::XmlDocument::parse(stateFile);

    juce::String initErrorMessage;

    if (savedState != nullptr && savedState->hasTagName("DEVICESETUP"))
        initErrorMessage = deviceManager.initialise(0, 2, savedState.get(), true);
    else
        initErrorMessage = deviceManager.initialiseWithDefaultDevices(0, 2);

    if (initErrorMessage.isNotEmpty())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::initialiseAudioDevice: オーディオデバイスの初期化に失敗しました。")
            + " errorMessage=" + initErrorMessage
            + ", stateFile=" + stateFile.getFullPathName());
    }
}

void AudioEngine::saveDeviceState() const
{
    auto file = getDeviceStateFile();

    if (auto xml = deviceManager.createStateXml())
    {
        auto parent = file.getParentDirectory();

        if (!parent.createDirectory())
        {
            juce::Logger::writeToLog(
                utf8Text("AudioEngine::saveDeviceState: 設定フォルダを作成できません。directory=")
                + parent.getFullPathName());
            return;
        }

        if (!xml->writeTo(file))
        {
            juce::Logger::writeToLog(
                utf8Text("AudioEngine::saveDeviceState: オーディオ設定の保存に失敗しました。filePath=")
                + file.getFullPathName());
        }
    }
}

int AudioEngine::getOutputChannelPairCount() const
{
    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
        return 0;

    auto channelCount = device->getOutputChannelNames().size();

    if (channelCount <= 0)
        return 0;

    return (channelCount + 1) / 2;
}

int AudioEngine::getActiveOutputChannelPair() const
{
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);
    auto firstChannel = setup.outputChannels.findNextSetBit(0);

    if (firstChannel < 0)
        return 0;

    return firstChannel / 2;
}

juce::String AudioEngine::getOutputChannelPairName(int pairIndex) const
{
    auto firstChannel = pairIndex * 2;
    auto secondChannel = firstChannel + 1;
    auto label = "CH" + juce::String(firstChannel + 1) + "-" + juce::String(secondChannel + 1);

    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
        return label;

    auto names = device->getOutputChannelNames();

    if (juce::isPositiveAndBelow(firstChannel, names.size()))
    {
        label += "  " + names[firstChannel];

        if (juce::isPositiveAndBelow(secondChannel, names.size()))
            label += " + " + names[secondChannel];
    }

    return label;
}

juce::String AudioEngine::setActiveOutputChannelPair(int pairIndex)
{
    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
    {
        auto message = utf8Text("AudioEngine::setActiveOutputChannelPair: オーディオデバイスが開いていません。pairIndex=")
            + juce::String(pairIndex);
        juce::Logger::writeToLog(message);
        return message;
    }

    auto channelCount = device->getOutputChannelNames().size();
    auto firstChannel = pairIndex * 2;

    if (firstChannel < 0 || firstChannel >= channelCount)
    {
        auto message = utf8Text("AudioEngine::setActiveOutputChannelPair: チャンネル範囲外です。pairIndex=")
            + juce::String(pairIndex)
            + ", firstChannel=" + juce::String(firstChannel)
            + ", channelCount=" + juce::String(channelCount)
            + ", deviceName=" + device->getName();
        juce::Logger::writeToLog(message);
        return message;
    }

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);
    setup.useDefaultOutputChannels = false;
    setup.outputChannels.clear();
    setup.outputChannels.setBit(firstChannel, true);

    if (firstChannel + 1 < channelCount)
        setup.outputChannels.setBit(firstChannel + 1, true);

    auto errorMessage = deviceManager.setAudioDeviceSetup(setup, true);

    if (errorMessage.isNotEmpty())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::setActiveOutputChannelPair: 出力チャンネルの切り替えに失敗しました。pairIndex=")
            + juce::String(pairIndex)
            + ", channels=" + setup.outputChannels.toString(2)
            + ", deviceName=" + device->getName()
            + ", errorMessage=" + errorMessage);
    }

    return errorMessage;
}

bool AudioEngine::playCue(const Cue& cue, double startPositionSeconds, double fadeInOverrideSeconds,
                          double autoGainDecibels)
{
    // オーディオファイル未設定のキューは「待機キュー」として扱い、
    // 指定秒数だけ再生中の状態を維持したあと自然終了させる
    if (cue.audioFile == juce::File())
    {
        const juce::ScopedLock lock(voicesLock);
        auto nowMs = juce::Time::getMillisecondCounterHiRes();
        pendingWaits.add({ cue.id,
                           nowMs,
                           nowMs + juce::jmax(0.0, cue.waitSeconds) * 1000.0 });
        return true;
    }

    auto newVoice = std::make_unique<CuePlaybackVoice>(cue, formatManager, readAheadThread, autoGainDecibels);

    if (!newVoice->isValid())
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::playCue: キューの再生に失敗しました(ファイルを読み込めません)。")
            + " cueId=" + cue.id +
            ", cueName=" + cue.name +
            ", filePath=" + cue.audioFile.getFullPathName()
            + ", startPositionSeconds=" + juce::String(startPositionSeconds, 3));
        return false;
    }

    auto* voicePointer = newVoice.get();

    {
        const juce::ScopedLock lock(voicesLock);
        activeVoices.add(newVoice.release());
    }

    // addInputSourceを呼ぶとmixer側の現在のサンプルレートでprepareToPlayが自動的に呼ばれる
    mixer.addInputSource(voicePointer, false);
    voicePointer->start(startPositionSeconds, fadeInOverrideSeconds);
    return true;
}

bool AudioEngine::fadeInPlayingCue(const juce::String& cueId, double fadeSeconds)
{
    const juce::ScopedLock lock(voicesLock);
    auto foundVoice = false;

    for (auto* voice : activeVoices)
    {
        if (voice->getCueId() == cueId && !voice->hasFinishedPlaying())
        {
            voice->fadeInFromCurrentGain(fadeSeconds);
            foundVoice = true;
        }
    }

    if (foundVoice)
        return true;

    for (auto& wait : pendingWaits)
    {
        if (wait.cueId == cueId)
            return true;
    }

    juce::Logger::writeToLog(
        utf8Text("AudioEngine::fadeInPlayingCue: 再生中のキューが見つかりません。cueId=")
        + cueId
        + ", fadeSeconds=" + juce::String(fadeSeconds, 3));
    return false;
}

void AudioEngine::fadeOutPlayingCue(const juce::String& cueId, double fadeSeconds)
{
    const juce::ScopedLock lock(voicesLock);
    auto foundVoice = false;

    for (auto* voice : activeVoices)
    {
        if (voice->getCueId() == cueId && !voice->hasFinishedPlaying())
        {
            voice->fadeOutAndStop(fadeSeconds);
            foundVoice = true;
        }
    }

    for (int index = pendingWaits.size(); --index >= 0;)
    {
        if (pendingWaits.getReference(index).cueId == cueId)
        {
            pendingWaits.remove(index);
            foundVoice = true;
        }
    }

    if (!foundVoice)
    {
        juce::Logger::writeToLog(
            utf8Text("AudioEngine::fadeOutPlayingCue: 再生中のキューが見つかりません。cueId=")
            + cueId
            + ", fadeSeconds=" + juce::String(fadeSeconds, 3));
    }
}

void AudioEngine::updatePlayingCueFadeDurations(const juce::String& cueId, double fadeInSeconds, double fadeOutSeconds)
{
    const juce::ScopedLock lock(voicesLock);

    for (auto* voice : activeVoices)
    {
        if (voice->getCueId() == cueId && !voice->hasFinishedPlaying())
            voice->setFadeDurations(fadeInSeconds, fadeOutSeconds);
    }
}

void AudioEngine::updatePlayingCueGain(const juce::String& cueId, double cueGainDecibels, double autoGainDecibels)
{
    const juce::ScopedLock lock(voicesLock);

    for (auto* voice : activeVoices)
    {
        if (voice->getCueId() == cueId && !voice->hasFinishedPlaying())
            voice->setGainDecibels(cueGainDecibels, autoGainDecibels);
    }
}

void AudioEngine::updatePlayingAutoGainForAllVoices(const std::function<double(const juce::File&)>& gainResolver)
{
    if (gainResolver == nullptr)
        return;

    const juce::ScopedLock lock(voicesLock);

    for (auto* voice : activeVoices)
    {
        if (!voice->hasFinishedPlaying())
            voice->setAutoGainDecibels(gainResolver(voice->getAudioFile()));
    }
}

juce::Array<AudioEngine::PlaybackSnapshot> AudioEngine::capturePlaybackSnapshots() const
{
    const juce::ScopedLock lock(voicesLock);
    juce::Array<PlaybackSnapshot> snapshots;

    for (auto* voice : activeVoices)
    {
        if (voice->hasFinishedPlaying())
            continue;

        PlaybackSnapshot snapshot;
        snapshot.cueId = voice->getCueId();
        snapshot.isWait = false;
        snapshot.positionSeconds = voice->getCurrentPositionSeconds();
        snapshots.add(snapshot);
    }

    auto nowMs = juce::Time::getMillisecondCounterHiRes();

    for (auto& wait : pendingWaits)
    {
        PlaybackSnapshot snapshot;
        snapshot.cueId = wait.cueId;
        snapshot.isWait = true;
        snapshot.remainingWaitSeconds = juce::jmax(0.0, (wait.endTimeMs - nowMs) / 1000.0);
        snapshots.add(snapshot);
    }

    return snapshots;
}

juce::Array<AudioEngine::PlaybackProgress> AudioEngine::getPlaybackProgress() const
{
    const juce::ScopedLock lock(voicesLock);
    juce::Array<PlaybackProgress> progressList;
    auto nowMs = juce::Time::getMillisecondCounterHiRes();

    for (auto* voice : activeVoices)
    {
        if (voice->hasFinishedPlaying())
            continue;

        PlaybackProgress progress;
        progress.cueId = voice->getCueId();
        progress.positionSeconds = juce::jmax(0.0, voice->getCurrentPositionSeconds());
        progress.lengthSeconds = juce::jmax(0.0, voice->getLengthInSeconds());
        progress.isWait = false;
        progressList.add(progress);
    }

    for (auto& wait : pendingWaits)
    {
        PlaybackProgress progress;
        progress.cueId = wait.cueId;
        progress.lengthSeconds = juce::jmax(0.0, (wait.endTimeMs - wait.startTimeMs) / 1000.0);
        progress.positionSeconds = juce::jlimit(0.0, progress.lengthSeconds, (nowMs - wait.startTimeMs) / 1000.0);
        progress.isWait = true;
        progressList.add(progress);
    }

    return progressList;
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
    juce::StringArray manuallyFinishedCueIds;

    {
        const juce::ScopedLock lock(voicesLock);

        for (int index = activeVoices.size(); --index >= 0;)
        {
            auto* voice = activeVoices.getUnchecked(index);

            if (voice->hasFinishedPlaying())
            {
                if (voice->wasStoppedManually())
                    manuallyFinishedCueIds.add(voice->getCueId());
                else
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
    if (onCueFinished != nullptr)
    {
        for (auto& cueId : naturallyFinishedCueIds)
            onCueFinished(cueId, false);

        for (auto& cueId : manuallyFinishedCueIds)
            onCueFinished(cueId, true);
    }
}
