#pragma once

#include <JuceHeader.h>
#include "Cue.h"
#include "CuePlaybackVoice.h"
#include "LoudnessAnalyzer.h"

// オーディオデバイスの管理と、複数キューの同時再生を統括するクラス。
// 内部でjuce::MixerAudioSourceを使い、複数のCuePlaybackVoiceを合成して
// 1つのオーディオデバイス出力に送る。
// また、オーディオファイル未設定のキューは「待機キュー」として扱い、
// 指定秒数のあいだ再生中の状態を維持したあと終了通知を出す。
class AudioEngine : private juce::Timer
{
public:
    explicit AudioEngine(juce::AudioFormatManager& formatManagerToUse);
    ~AudioEngine() override;

    juce::AudioDeviceManager& getDeviceManager() { return deviceManager; }

    // 現在のデバイスが持つステレオペアの数。CH1-2 が 0、CH3-4 が 1。
    int getOutputChannelPairCount() const;
    int getActiveOutputChannelPair() const;
    juce::String getOutputChannelPairName(int pairIndex) const;
    // 失敗したときはエラーメッセージを返す。成功時は空文字。
    juce::String setActiveOutputChannelPair(int pairIndex);
    void saveDeviceState() const;

    // アプリ全体のマスターボリューム(0〜100%)。キューごとのゲインとは別に最終出力へ適用する。
    void setMasterVolumePercent(double percent);
    double getMasterVolumePercent() const;
    void setMasterMuted(bool shouldMute);
    bool isMasterMuted() const;
    void loadMasterVolumeSettings();
    void saveMasterVolumeSettings() const;

    // 各ファイルの音量を自動で揃える(LUFSノーマライズ)設定
    void setAutoVolumeEnabled(bool shouldEnable);
    bool isAutoVolumeEnabled() const;
    void setAutoVolumeTargetLufs(double targetLufs);
    double getAutoVolumeTargetLufs() const;
    void loadAutoVolumeSettings();
    void saveAutoVolumeSettings() const;

    // 再生中のキューを、割り込み後に続きから戻すために保持する情報
    struct PlaybackSnapshot
    {
        juce::String cueId;
        bool isWait = false;
        double positionSeconds = 0.0;
        double remainingWaitSeconds = 0.0;
    };

    // 再生の開始に成功したかどうかを返す(オーディオファイルが無効な場合などはfalse)。
    // startPositionSeconds はファイル先頭からの開始位置(秒)。待機キューでは使わない。
    // fadeInOverrideSeconds が 0 以上のときは、その秒数で無音から再生を始める。
    // autoGainDecibels は自動音量揃えによる追加のゲイン補正(dB)。
    bool playCue(const Cue& cue, double startPositionSeconds = 0.0, double fadeInOverrideSeconds = -1.0,
                 double autoGainDecibels = 0.0);
    // 鳴っているキューの音量を、再生位置を保ったまま設定音量まで上げる。鳴っていなければ false。
    bool fadeInPlayingCue(const juce::String& cueId, double fadeSeconds);
    // 鳴っているキューを指定秒数で無音にし、終わったら止める。
    void fadeOutPlayingCue(const juce::String& cueId, double fadeSeconds);
    // 再生中ボイスが次の停止で使うフェード秒だけを更新する。進行中の音量変化は変えない。
    void updatePlayingCueFadeDurations(const juce::String& cueId, double fadeInSeconds, double fadeOutSeconds);
    // 再生中ボイスの個別ゲインと自動音量揃えゲインを滑らかに更新する。
    void updatePlayingCueGain(const juce::String& cueId, double cueGainDecibels, double autoGainDecibels);
    // 再生中の全ボイスに対して、ファイルごとの自動音量揃え補正ゲインを再計算して適用する。
    void updatePlayingAutoGainForAllVoices(const std::function<double(const juce::File&)>& gainResolver);
    void stopCue(const juce::String& cueId, bool useFadeOut);
    void stopAll(bool useFadeOut);
    bool isCuePlaying(const juce::String& cueId) const;
    juce::Array<PlaybackSnapshot> capturePlaybackSnapshots() const;

    struct PlaybackProgress
    {
        juce::String cueId;
        double positionSeconds = 0.0;
        double lengthSeconds = 0.0;
        bool isWait = false;
    };

    juce::Array<PlaybackProgress> getPlaybackProgress() const;

    // キューの再生ボイスが終了したとき、メッセージスレッド上で呼び出される。
    // stoppedManually が true のときは停止操作による終了。
    std::function<void(const juce::String& cueId, bool stoppedManually)> onCueFinished;

private:
    // 待機キュー(ファイル未設定のキュー)の再生中状態を表すエントリ
    struct PendingWait
    {
        juce::String cueId;
        double startTimeMs;
        double endTimeMs; // juce::Time::getMillisecondCounterHiRes()基準の終了予定時刻
    };

    void timerCallback() override;
    void initialiseAudioDevice();
    void applyMasterGainToPlayer();
    static juce::File getDeviceStateFile();
    static juce::File getMasterVolumeSettingsFile();
    static juce::File getAutoVolumeSettingsFile();

    juce::AudioFormatManager& formatManager;
    juce::AudioDeviceManager deviceManager;
    juce::AudioSourcePlayer audioSourcePlayer;
    juce::MixerAudioSource mixer;

    // ファイル読み込み(特にMP3/M4Aなど圧縮音声のデコード)をリアルタイムの
    // オーディオコールバックスレッドから切り離し、専用スレッドで先読みするために使う
    juce::TimeSliceThread readAheadThread;

    juce::OwnedArray<CuePlaybackVoice> activeVoices;
    juce::Array<PendingWait> pendingWaits;
    mutable juce::CriticalSection voicesLock;

    double masterVolumePercent = 100.0;
    bool masterMuted = false;
    bool autoVolumeEnabled = true;
    double autoVolumeTargetLufs = LoudnessAnalyzer::defaultTargetLufs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};
