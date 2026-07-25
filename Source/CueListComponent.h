#pragma once

#include <JuceHeader.h>
#include "CueList.h"
#include "AudioEngine.h"

// キュー一覧をテーブル形式で表示するコンポーネント。
// 行クリックで選択、ダブルクリックで再生要求、ファイルのドラッグ&ドロップでキュー追加に対応する。
// また、再生中のキューが目で分かるよう、再生状態の表示を一定間隔で更新する。
class CueListComponent : public juce::Component,
                          public juce::TableListBoxModel,
                          public juce::FileDragAndDropTarget,
                          public juce::ChangeListener,
                          private juce::Timer
{
public:
    CueListComponent(CueList& cueListToDisplay, AudioEngine& audioEngineToUse);
    ~CueListComponent() override;

    void resized() override;

    int getNumRows() override;
    void paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
    void paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
    void cellClicked(int rowNumber, int columnId, const juce::MouseEvent& event) override;
    void cellDoubleClicked(int rowNumber, int columnId, const juce::MouseEvent& event) override;
    void selectedRowsChanged(int lastRowSelected) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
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
        fadeColumn,
        loopColumn,
        autoAdvanceColumn
    };

    void refreshTableContent();
    void timerCallback() override;

    CueList& cueList;
    AudioEngine& audioEngine;
    juce::TableListBox table;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueListComponent)
};
