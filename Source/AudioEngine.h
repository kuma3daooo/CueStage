#pragma once

#include <JuceHeader.h>
#include "Cue.h"
#include "CuePlaybackVoice.h"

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

    // 再生の開始に成功したかどうかを返す(オーディオファイルが無効な場合などはfalse)
    bool playCue(const Cue& cue);
    void stopCue(const juce::String& cueId, bool useFadeOut);
    void stopAll(bool useFadeOut);
    bool isCuePlaying(const juce::String& cueId) const;

    // キューが停止操作によらず自然に再生し終わったときに、
    // メッセージスレッド上で呼び出されるコールバック(自動継続の起点として使う)
    std::function<void(const juce::String& cueId)> onCueFinished;

private:
    // 待機キュー(ファイル未設定のキュー)の再生中状態を表すエントリ
    struct PendingWait
    {
        juce::String cueId;
        double endTimeMs; // juce::Time::getMillisecondCounterHiRes()基準の終了予定時刻
    };

    void timerCallback() override;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};
