#pragma once

#include <JuceHeader.h>
#include "Cue.h"
#include "CueList.h"
#include "AudioEngine.h"
#include "CueListComponent.h"
#include "CueEditorPanel.h"
#include "Utf8Text.h"

// アプリケーションのメイン画面。
// ツールバー(Go/再生/停止/全停止/キュー追加削除/保存読込/各種設定)と、
// キュー一覧・キュー編集パネルをまとめて配置する。
// キーボードショートカットはApplicationCommandManagerで管理し、
// ユーザーが自由に割り当てを変更・保存できる。
class MainComponent : public juce::Component,
                      public juce::ApplicationCommandTarget,
                      private juce::ChangeListener
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override;
    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& result) override;
    bool perform(const InvocationInfo& info) override;

private:
    enum CommandIds
    {
        commandGoCue = 1,
        commandPlaySelectedCue,
        commandStopSelectedCue,
        commandStopAllCues,
        commandAddCueFromFile,
        commandAddEmptyCue,
        commandRemoveSelectedCue,
        commandSelectPreviousCue,
        commandSelectNextCue,
        commandOpenProject,
        commandSaveProject,
        commandShowAudioSettings,
        commandShowKeyMappings
    };

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void addCueFromFileChooser();
    void addEmptyCue();
    void removeSelectedCue();
    void goCue();
    void playSelectedCue();
    void stopSelectedCue();
    void stopAllCues();
    void selectAdjacentCue(int offset);

    // キューの再生が自然に終わったときに呼ばれ、自動継続(オートフォロー)を処理する
    void handleCueFinished(const juce::String& cueId);

    // 再生を開始し、失敗した場合はエラーダイアログを表示する
    bool startCuePlayback(const Cue& cue);

    void saveProject();
    void saveProjectAs();
    void openProject();

    void showKeyMappingsEditor();
    void loadKeyMappings();
    void saveKeyMappings();
    static juce::File getKeyMappingsFile();

    juce::AudioFormatManager formatManager;
    CueList cueList;
    AudioEngine audioEngine;

    CueListComponent cueListComponent;
    CueEditorPanel cueEditorPanel;

    juce::ApplicationCommandManager commandManager;

    juce::TextButton goButton { "Go" };
    juce::TextButton playButton { utf8Text("再生") };
    juce::TextButton stopButton { utf8Text("停止") };
    juce::TextButton stopAllButton { utf8Text("全停止") };
    juce::TextButton addCueButton { utf8Text("キュー追加") };
    juce::TextButton addEmptyCueButton { utf8Text("空キュー追加") };
    juce::TextButton removeCueButton { utf8Text("キュー削除") };
    juce::TextButton openButton { utf8Text("開く") };
    juce::TextButton saveButton { utf8Text("保存") };
    juce::TextButton audioSettingsButton { utf8Text("オーディオ設定") };
    juce::TextButton keyMappingsButton { utf8Text("ショートカット") };

    juce::File currentProjectFile;
    std::unique_ptr<juce::FileChooser> activeFileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
