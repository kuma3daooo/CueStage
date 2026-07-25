#pragma once

#include <JuceHeader.h>

// 1つの再生キューを表すデータクラス
class Cue
{
public:
    Cue();

    juce::String id;          // キューを一意に識別するID(内部管理用)
    juce::String cueNumber;   // 画面に表示するキュー番号(例: "1", "2.1")
    juce::String name;        // キュー名
    juce::Colour colorLabel;  // キューのカラーラベル
    juce::File audioFile;     // 再生するオーディオファイル(未設定の場合は待機キューとして扱う)
    double gainDecibels;      // 再生ゲイン(dB)
    double fadeInSeconds;     // フェードイン時間(秒)
    double fadeOutSeconds;    // フェードアウト時間(秒)
    bool loopEnabled;         // ループ再生の有無
    double waitSeconds;       // オーディオファイル未設定のキューをGoしたときに待機する時間(秒)
    bool autoAdvanceEnabled;  // 再生が(停止操作ではなく)自然に終わったとき、次のキューを自動再生するか

    // プロジェクトファイル保存用にjuce::varへ変換する
    juce::var toVar() const;

    // プロジェクトファイル読込用にjuce::varから復元する
    static Cue fromVar(const juce::var& sourceVar);
};
