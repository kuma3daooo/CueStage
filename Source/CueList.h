#pragma once

#include <JuceHeader.h>
#include "Cue.h"

// キューの並び・選択状態を管理するクラス
// 変更があった場合はChangeBroadcasterを通じてUIに通知する
class CueList : public juce::ChangeBroadcaster
{
public:
    enum class InterruptSourceKind
    {
        none,
        cue,
        file
    };

    CueList();

    int getNumCues() const;
    Cue& getCue(int index);
    const Cue& getCue(int index) const;
    Cue* findCueById(const juce::String& cueId);
    const Cue* findCueById(const juce::String& cueId) const;

    // insertIndexが範囲外の場合は末尾に追加し、追加後のインデックスを返す
    int addCue(const Cue& cue, int insertIndex = -1);
    void removeCue(int index);
    void moveCue(int fromIndex, int toIndex);

    int getSelectedIndex() const;
    void setSelectedIndex(int index);

    void clear();

    bool isRandomPlaybackEnabled() const;
    void setRandomPlaybackEnabled(bool shouldEnable);

    InterruptSourceKind getInterruptSourceKind() const;
    const juce::String& getInterruptCueId() const;
    const juce::File& getInterruptFile() const;
    void setInterruptCue(const juce::String& cueId);
    void setInterruptFile(const juce::File& file);
    void clearInterruptSource();

    // プロジェクトファイルの保存・読込用
    juce::var toVar() const;
    void restoreFromVar(const juce::var& sourceVar);

private:
    static juce::String interruptSourceKindToString(InterruptSourceKind kind);
    static InterruptSourceKind interruptSourceKindFromString(const juce::String& text);

    juce::Array<Cue> cues;
    int selectedIndex = -1;
    bool randomPlaybackEnabled = false;
    InterruptSourceKind interruptSourceKind = InterruptSourceKind::none;
    juce::String interruptCueId;
    juce::File interruptFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueList)
};
