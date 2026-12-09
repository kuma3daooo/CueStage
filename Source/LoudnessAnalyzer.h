#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <deque>
#include <string>
#include <unordered_map>
#include <unordered_set>

// 1つのオーディオファイルのラウドネス測定結果(ITU-R BS.1770-4 / EBU R128 準拠)
struct LoudnessMeasurement
{
    bool valid = false;
    bool isSilent = false;
    double integratedLufs = -70.0;
    double samplePeakDbfs = -120.0;
};

// 目標ラウドネスとピーク上限から計算した自動補正ゲイン
struct NormalizationGainResult
{
    double gainDecibels = 0.0;
    bool peakLimited = false;
};

// ITU-R BS.1770-4 / EBU R128 に基づくラウドネス測定と自動補正ゲイン算出
namespace LoudnessAnalyzer
{
    constexpr double defaultTargetLufs = -14.0;
    constexpr double minTargetLufs = -24.0;
    constexpr double maxTargetLufs = -6.0;
    constexpr double defaultPeakCeilingDbfs = -1.0;
    constexpr double minNormalizationGainDb = -24.0;
    constexpr double maxNormalizationGainDb = 18.0;

    // オーディオファイル全体を読み取り、Integrated Loudness (LUFS) と最大サンプルピーク(dBFS)を測定する。
    // shouldCancel が指定されており true になった場合は途中で中断して valid=false を返す。
    LoudnessMeasurement measureFile(const juce::File& file,
                                    juce::AudioFormatManager& formatManager,
                                    const std::atomic<bool>* shouldCancel = nullptr);

    // 既にデコード済みのオーディオバッファからラウドネスを測定する(テストや直接計測用)。
    LoudnessMeasurement measureBuffer(const juce::AudioBuffer<float>& buffer, double sampleRate);

    // 測定結果と目標ラウドネス(LUFS)・ピーク上限(dBFS)から、適用すべき補正ゲイン(dB)を計算する。
    NormalizationGainResult calculateNormalizationGain(const LoudnessMeasurement& measurement,
                                                       double targetLufs = defaultTargetLufs,
                                                       double peakCeilingDbfs = defaultPeakCeilingDbfs);

    // キャッシュ用のファイル識別子(パス・更新日時・サイズ)を生成する。
    juce::String makeFileSignature(const juce::File& file);
}

// バックグラウンドスレッドでオーディオファイルのラウドネスを解析し、
// メモリとディスクにキャッシュするクラス。
// 解析が進むと juce::ChangeBroadcaster を通じてメッセージスレッドへ通知する。
class LoudnessCache : public juce::ChangeBroadcaster,
                      private juce::Thread
{
public:
    LoudnessCache();
    ~LoudnessCache() override;

    // 指定ファイルの解析をバックグラウンドキューに追加する(解析済み・待機中なら何もしない)。
    void requestAnalysis(const juce::File& file);
    void requestAnalysis(const juce::Array<juce::File>& files);

    // キャッシュ済みの測定結果を取得する。未解析の場合は false を返す。
    bool getMeasurement(const juce::File& file, LoudnessMeasurement& outMeasurement) const;

    // 指定ファイルが解析待ちまたは解析中かどうかを返す。
    bool isFilePending(const juce::File& file) const;

    // 解析待ち + 解析中のファイル件数を返す。
    int getPendingCount() const;

    // 現在の自動音量揃え設定に基づいて、指定ファイルへ適用すべき補正ゲイン(dB)を返す。
    // 自動音量揃えが OFF または未解析・無効の場合は 0.0 dB を返す。
    NormalizationGainResult computeEffectiveGain(const juce::File& file,
                                                 bool autoVolumeEnabled,
                                                 double targetLufs) const;

private:
    struct PendingItem
    {
        juce::File file;
        std::string signature;
    };

    void run() override;
    void loadDiskCache();
    void saveDiskCache() const;
    static juce::File getCacheFile();

    juce::AudioFormatManager workerFormatManager;

    mutable juce::CriticalSection lock;
    std::unordered_map<std::string, LoudnessMeasurement> measurements;
    std::deque<PendingItem> pendingQueue;
    std::unordered_set<std::string> pendingSignatures;
    std::string currentlyAnalyzingSignature;
    bool diskCacheDirty = false;

    std::atomic<bool> cancelRequested { false };
    juce::WaitableEvent wakeUpEvent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoudnessCache)
};
