#pragma once

#include <JuceHeader.h>
#include "Cue.h"

// 1つのキューの再生を担当するクラス。
// オーディオファイルの読み込み、フェードイン/フェードアウト、ループ再生を管理する。
// AudioEngineが保持するMixerAudioSourceに入力ソースとして登録して使用する。
class CuePlaybackVoice : public juce::AudioSource
{
public:
    CuePlaybackVoice(const Cue& cueToPlay, juce::AudioFormatManager& formatManagerToUse,
                      juce::TimeSliceThread& readAheadThreadToUse,
                      double autoGainDecibelsToUse = 0.0);
    ~CuePlaybackVoice() override;

    // オーディオファイルの読み込みに成功したかどうか
    bool isValid() const;

    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;

    // 再生を開始する(フェードイン時間が設定されていれば自動的にフェードインする)。
    // startPositionSeconds はファイル先頭からの開始位置(秒)。
    // fadeInOverrideSeconds が 0 以上のときは、キューに保存されたフェードイン秒の代わりにその秒数で上げる。
    void start(double startPositionSeconds = 0.0, double fadeInOverrideSeconds = -1.0);

    // 再生位置はそのまま、今の音量からキューの設定音量まで上げる。
    void fadeInFromCurrentGain(double fadeSeconds);

    // 次の再生開始・停止で使う秒数だけを更新する。進行中の音量変化は変えない。
    void setFadeDurations(double newFadeInSeconds, double newFadeOutSeconds);

    // 再生中のゲイン(キュー個別ゲインと自動音量揃え補正ゲイン)を滑らかに更新する。
    void setGainDecibels(double newCueGainDecibels, double newAutoGainDecibels, double rampSeconds = 0.05);
    void setAutoGainDecibels(double newAutoGainDecibels, double rampSeconds = 0.05);

    double getCurrentPositionSeconds() const;
    double getLengthInSeconds() const;

    // フェードアウトしながら停止する。fadeSecondsが0以下の場合は即座に停止する
    void fadeOutAndStop(double fadeSeconds);

    // 再生が完了し、AudioEngine側で破棄してよい状態かどうか
    bool hasFinishedPlaying() const;

    // 停止操作(fadeOutAndStop)によって終了したかどうか。
    // falseのまま終了した場合は「最後まで自然に再生し終わった」ことを意味する。
    bool wasStoppedManually() const { return stoppedManually; }

    juce::String getCueId() const { return cueId; }
    const juce::File& getAudioFile() const { return audioFile; }
    double getFadeOutSeconds() const { return fadeOutSeconds; }

private:
    void applyGainToBuffer(juce::AudioBuffer<float>& buffer);
    void beginGainRamp(float newTargetGain, double fadeSeconds, bool stopWhenSilent);
    void updateTargetGainLocked(double rampSeconds);

    juce::String cueId;
    juce::String cueName;
    juce::File audioFile;
    double fadeInSeconds;
    double fadeOutSeconds;
    bool loopEnabled;
    double cueGainDecibels;
    double autoGainDecibels;
    float targetGain;

    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    juce::AudioTransportSource transportSource;

    mutable juce::SpinLock gainLock;
    juce::LinearSmoothedValue<float> gainSmoother;
    double currentSampleRate = 44100.0;
    bool isFadingOutToStop = false;
    bool finished = false;
    bool stoppedManually = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CuePlaybackVoice)
};
