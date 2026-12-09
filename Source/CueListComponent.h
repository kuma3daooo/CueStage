#pragma once

#include <JuceHeader.h>
#include "CueList.h"
#include "AudioEngine.h"
#include "LoudnessAnalyzer.h"

// キュー一覧をテーブル形式で表示するコンポーネント。
// 行クリックで選択、ダブルクリックで再生要求、音源ファイルのドラッグ&ドロップで
// ドロップ位置へのキュー追加に対応する。
// また、再生中のキューが目で分かるよう、再生状態の表示を一定間隔で更新する。
class CueListComponent : public juce::Component,
                          public juce::TableListBoxModel,
                          public juce::FileDragAndDropTarget,
                          public juce::ChangeListener,
                          private juce::Timer
{
public:
    CueListComponent(CueList& cueListToDisplay, AudioEngine& audioEngineToUse,
                     juce::AudioFormatManager& formatManagerToUse,
                     LoudnessCache& loudnessCacheToUse);
    ~CueListComponent() override;

    void resized() override;
    void refreshLoudnessDisplay();
    void ensureSelectedRowHighlighted();
    juce::String getTotalDurationText() const;
    juce::String getCueDurationText(int rowIndex) const;
    static juce::String formatDuration(double durationSeconds);

    int getNumRows() override;
    void paintOverChildren(juce::Graphics& g) override;
    void paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
    void paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
    void cellClicked(int rowNumber, int columnId, const juce::MouseEvent& event) override;
    void cellDoubleClicked(int rowNumber, int columnId, const juce::MouseEvent& event) override;
    void selectedRowsChanged(int lastRowSelected) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    // ダブルクリック、またはキュー行の再生ボタン相当の操作があったときに呼ばれる
    std::function<void(int)> onCuePlayRequested;

private:
    enum ColumnIds
    {
        playingColumn = 1,
        cueNumberColumn,
        nameColumn,
        colorColumn,
        gainColumn,
        autoGainColumn,
        fadeColumn,
        loopColumn,
        autoAdvanceColumn,
        durationColumn
    };

    void refreshTableContent();
    void rebuildDurations();
    void timerCallback() override;
    int getDropInsertIndex(int x, int y) const;
    void updateFileDragPosition(int x, int y);
    static double readAudioFileDurationSeconds(juce::AudioFormatManager& formatManager, const juce::File& file);
    juce::String signatureForCue(const Cue& cue) const;

    CueList& cueList;
    AudioEngine& audioEngine;
    juce::AudioFormatManager& formatManager;
    LoudnessCache& loudnessCache;
    juce::TableListBox table;
    juce::String totalDurationText;
    juce::Array<double> rowDurationSeconds;
    juce::StringArray rowDurationSignatures;
    double totalIncludedDurationSeconds = 0.0;
    int unknownDurationCount = 0;
    bool fileDragActive = false;
    int dropInsertIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueListComponent)
};
