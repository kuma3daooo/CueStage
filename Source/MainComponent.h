#pragma once

#include <JuceHeader.h>
#include "Cue.h"
#include "CueList.h"
#include "AudioEngine.h"
#include "LoudnessAnalyzer.h"
#include "CueListComponent.h"
#include "CueEditorPanel.h"
#include "NetworkSyncManager.h"
#include "NetworkSyncDialog.h"
#include "Utf8Text.h"

// アプリケーションのメイン画面。
// ツールバー(Go/再生/停止/全停止/キュー追加削除/保存読込/各種設定)と、
// キュー一覧・キュー編集パネルをまとめて配置する。
// キーボードショートカットはApplicationCommandManagerで管理し、
// ユーザーが自由に割り当てを変更・保存できる。
class MainComponent : public juce::Component,
                      public juce::ApplicationCommandTarget,
                      public juce::FileDragAndDropTarget,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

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
        commandAddCuesFromFolder,
        commandAddEmptyCue,
        commandRemoveSelectedCue,
        commandSelectPreviousCue,
        commandSelectNextCue,
        commandOpenProject,
        commandSaveProject,
        commandShowAudioSettings,
        commandShowKeyMappings,
        commandToggleRandomPlayback,
        commandPlayForcedInterrupt,
        commandShowInterruptSettings,
        commandPlayPreviousSong,
        commandPlayNextSong,
        commandToggleAutoVolume,
        commandShowNetworkSync
    };

    struct InterruptSession
    {
        bool active = false;
        juce::String playbackCueId;
        bool resumeWhenFinished = false;
        juce::Array<AudioEngine::PlaybackSnapshot> snapshots;
    };

    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void addCueFromFileChooser();
    void addCuesFromFolderChooser();
    void addEmptyCue();
    void removeSelectedCue();
    void goCue();
    void playSelectedCue();
    bool playCueAtIndex(int index);
    void stopSelectedCue();
    void stopAllCues();
    void fadeInSelectedCue();
    void fadeOutSelectedCue();
    void applyFadeTimesToAllCues();
    void refreshFadeButtonTexts();
    void showAppSettings();
    void stopForTrackChange();
    void selectAdjacentCue(int offset);
    void playAdjacentSong(int offset);
    void playAdjacentRandomSong(int offset);
    int findCueIndexById(const juce::String& cueId) const;
    int findPlaybackAnchorIndex() const;
    int getAdjacentSongIndex(int offset) const;
    bool canPlayAdjacentSong(int offset) const;
    void recordRandomHistory(const juce::String& cueId);
    void refreshNowPlayingLabel();
    void refreshPlaybackTime();
    void timerCallback() override;
    juce::String formatPlaybackClock(double positionSeconds, double lengthSeconds) const;
    void refreshOutputPairSelector();
    void updateWindowTitle();
    juce::String describePlayingCue(const Cue& cue) const;
    void applyRandomPlaybackEnabled(bool shouldEnable);
    void playForcedInterrupt();
    void showInterruptSettings();
    bool tryBuildInterruptCue(Cue& interruptCue, juce::String& failureMessage) const;
    juce::Array<AudioEngine::PlaybackSnapshot> captureSnapshotsForResume(const juce::String& interruptCueId) const;
    void resumeSavedPlayback(const juce::Array<AudioEngine::PlaybackSnapshot>& snapshots);
    void refreshInterruptStatus();
    void prunePlayedCueIds();
    int pickRandomUnplayedCueIndex(int excludedIndex, const juce::Array<int>& attemptedIndexes);
    bool playRandomCue(bool excludeSelectedCue, double fadeInOverrideSeconds = -1.0);

    // キューの再生が終わったときに呼ばれる。stoppedManually は停止操作による終了。
    void handleCueFinished(const juce::String& cueId, bool stoppedManually);

    // 再生を開始し、失敗した場合はエラーダイアログを表示する。
    // countInRandomCycle が true でランダムが ON のとき、成功したキューをその周回の候補から外す。
    // selectPlayingCue が true のとき、再生開始したキューを一覧上で自動選択する。
    bool startCuePlayback(const Cue& cue, double startPositionSeconds, bool notifyOnFailure, bool countInRandomCycle,
                          double fadeInOverrideSeconds = -1.0, bool selectPlayingCue = true);

    void saveProject();
    void saveProjectAs();
    void openProject();

    void showKeyMappingsEditor();
    void loadKeyMappings();
    void saveKeyMappings();
    static juce::File getKeyMappingsFile();

    void refreshMasterVolumeControls();
    void handleMasterVolumeSliderChanged();
    void toggleMasterMute();

    void refreshAutoVolumeControls();
    void applyAutoVolumeEnabled(bool shouldEnable);
    void handleAutoVolumeTargetChanged();
    void applyAutoVolumeToPlayingVoices();
    void scheduleLoudnessAnalysisForAllCues();
    void refreshTotalDurationLabel();

    void showNetworkSyncDialog();
    void refreshNetworkSyncButton();
    void handleNetworkSyncStatusChanged();
    void publishNetworkSnapshot();
    void publishNetworkPlaybackTick();
    juce::var buildNetworkStateSnapshot() const;
    juce::var buildNetworkPlaybackTick() const;
    void handleRemoteCommand(const NetworkSyncManager::RemoteCommand& command);
    void handleFollowerSyncEvent(const NetworkSyncManager::SyncEvent& event);
    void executeFollowerSyncEventNow(const NetworkSyncManager::SyncEvent& event);
    int findCueIndexForSyncEvent(const NetworkSyncManager::SyncEvent& event) const;
    void broadcastHostSyncEvent(const NetworkSyncManager::SyncEvent& event);

    juce::AudioFormatManager formatManager;
    CueList cueList;
    AudioEngine audioEngine;
    LoudnessCache loudnessCache;

    CueListComponent cueListComponent;
    CueEditorPanel cueEditorPanel;

    juce::ApplicationCommandManager commandManager;

    juce::TextButton goButton { "Go" };
    juce::TextButton playButton { utf8Text("再生") };
    juce::TextButton stopButton { utf8Text("停止") };
    juce::TextButton stopAllButton { utf8Text("全停止") };
    juce::TextButton previousSongButton { utf8Text("前の曲") };
    juce::TextButton nextSongButton { utf8Text("次の曲") };
    juce::TextButton addCueButton { utf8Text("キュー追加") };
    juce::TextButton addFolderButton { utf8Text("フォルダ追加") };
    juce::TextButton addEmptyCueButton { utf8Text("空キュー追加") };
    juce::TextButton removeCueButton { utf8Text("キュー削除") };
    juce::TextButton openButton { utf8Text("開く") };
    juce::TextButton saveButton { utf8Text("保存") };
    juce::TextButton settingsButton { utf8Text("設定") };
    juce::TextButton networkSyncButton { utf8Text("リモート: OFF") };
    juce::TextButton settingsNetworkSyncButton { utf8Text("リモート/同期") };
    juce::TextButton audioSettingsButton { utf8Text("オーディオデバイス") };
    juce::TextButton keyMappingsButton { utf8Text("ショートカット") };
    juce::ToggleButton randomToggle { utf8Text("ランダム") };
    juce::ToggleButton autoVolumeToggle { utf8Text("自動音量揃え") };
    juce::ToggleButton settingsAutoVolumeToggle { utf8Text("各ファイルの音量を自動で揃える") };
    juce::Label autoVolumeTargetLabel { {}, utf8Text("目標音量") };
    juce::Slider autoVolumeTargetSlider;
    juce::Label toolbarFadeInLabel { {}, utf8Text("イン") };
    juce::Slider toolbarFadeInSlider;
    juce::TextButton fadeInButton { utf8Text("フェードイン") };
    juce::Label toolbarFadeOutLabel { {}, utf8Text("アウト") };
    juce::Slider toolbarFadeOutSlider;
    juce::TextButton fadeOutButton { utf8Text("フェードアウト") };
    juce::TextButton applyFadeButton { utf8Text("全キューに適用") };
    juce::TextButton interruptButton { utf8Text("割り込み") };
    juce::TextButton interruptSettingsButton { utf8Text("割り込み設定") };
    juce::Label outputPairLabel { {}, utf8Text("出力") };
    juce::ComboBox outputPairCombo;
    juce::Label interruptStatusLabel;
    juce::Label masterVolumeLabel { {}, utf8Text("音量") };
    juce::Slider masterVolumeSlider;
    juce::TextButton masterMuteButton { utf8Text("ミュート") };
    juce::Label nowPlayingLabel;
    juce::String playbackTimeText;
    juce::Label totalDurationLabel;

    juce::File currentProjectFile;
    juce::File lastAddedFolder;
    std::unique_ptr<juce::FileChooser> activeFileChooser;
    bool fileDragActive = false;

    InterruptSession interruptSession;
    juce::Random randomGenerator;
    juce::StringArray playedCueIdsThisCycle;
    juce::String lastRandomCueId;
    juce::String latestStartedCueId;
    juce::StringArray randomPlaybackHistory;
    int randomHistoryPosition = -1;
    bool suppressRandomHistory = false;
    bool updatingOutputPairSelector = false;
    bool suppressSyncBroadcast = false;
    bool isHandlingRemoteCommand = false;
    juce::String activeRemoteCommandClientId;
    std::unique_ptr<juce::DialogWindow> settingsWindow;
    std::unique_ptr<NetworkSyncDialog> networkSyncWindow;
    NetworkSyncManager networkSyncManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
