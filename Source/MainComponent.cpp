#include "MainComponent.h"
#include "AudioFileDrop.h"
#include "AppSettingsDialog.h"
#include "AudioSettingsDialog.h"
#include "InterruptSettingsDialog.h"
#include "OpusAudioFormat.h"
#include "ProjectFile.h"
#include "Utf8Text.h"
#include "WindowsMediaFoundationAudioFormat.h"

MainComponent::MainComponent()
    : audioEngine(formatManager),
      cueListComponent(cueList, audioEngine, formatManager, loudnessCache),
      cueEditorPanel(cueList, audioEngine, formatManager, loudnessCache)
{
    formatManager.registerBasicFormats();
    formatManager.registerFormat(new OpusAudioFormat(), false);

#if JUCE_WINDOWS
    // 標準のJUCEでは読み込めないM4A/MP4/AAC形式に対応するための追加フォーマット
    formatManager.registerFormat(new WindowsMediaFoundationAudioFormat(), false);
#endif

    addAndMakeVisible(cueListComponent);
    addAndMakeVisible(cueEditorPanel);

    addAndMakeVisible(goButton);
    addAndMakeVisible(playButton);
    addAndMakeVisible(stopButton);
    addAndMakeVisible(stopAllButton);
    addAndMakeVisible(previousSongButton);
    addAndMakeVisible(nextSongButton);
    addAndMakeVisible(addCueButton);
    addAndMakeVisible(addFolderButton);
    addAndMakeVisible(addEmptyCueButton);
    addAndMakeVisible(removeCueButton);
    addAndMakeVisible(openButton);
    addAndMakeVisible(saveButton);
    addAndMakeVisible(settingsButton);
    addAndMakeVisible(networkSyncButton);
    addAndMakeVisible(randomToggle);
    addAndMakeVisible(autoVolumeToggle);
    addAndMakeVisible(fadeInButton);
    addAndMakeVisible(fadeOutButton);
    addAndMakeVisible(interruptButton);
    addAndMakeVisible(interruptStatusLabel);
    addAndMakeVisible(masterVolumeLabel);
    addAndMakeVisible(masterVolumeSlider);
    addAndMakeVisible(masterMuteButton);
    addAndMakeVisible(nowPlayingLabel);
    addAndMakeVisible(totalDurationLabel);

    nowPlayingLabel.setOpaque(true);
    nowPlayingLabel.setJustificationType(juce::Justification::centredLeft);
    nowPlayingLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    nowPlayingLabel.setColour(juce::Label::backgroundColourId, juce::Colour(0xff143024));
    nowPlayingLabel.setFont(juce::Font(juce::FontOptions(16.0f)));

    totalDurationLabel.setOpaque(true);
    totalDurationLabel.setJustificationType(juce::Justification::centredLeft);
    totalDurationLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    totalDurationLabel.setColour(juce::Label::backgroundColourId, juce::Colour(0xff1a1a1a));
    totalDurationLabel.setFont(juce::Font(15.0f));

    toolbarFadeInLabel.setJustificationType(juce::Justification::centredRight);
    toolbarFadeInLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    toolbarFadeOutLabel.setJustificationType(juce::Justification::centredRight);
    toolbarFadeOutLabel.setColour(juce::Label::textColourId, juce::Colours::white);

    for (auto* slider : { &toolbarFadeInSlider, &toolbarFadeOutSlider })
    {
        slider->setRange(0.0, 30.0, 0.1);
        slider->setValue(2.0, juce::dontSendNotification);
        slider->setTextValueSuffix(" s");
        slider->setSliderStyle(juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 22);
        slider->setMouseClickGrabsKeyboardFocus(false);
        slider->onValueChange = [this] { refreshFadeButtonTexts(); };
    }
    refreshFadeButtonTexts();

    interruptButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff8a2b2b));
    interruptStatusLabel.setJustificationType(juce::Justification::centredLeft);
    interruptStatusLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    outputPairLabel.setJustificationType(juce::Justification::centredRight);
    outputPairLabel.setColour(juce::Label::textColourId, juce::Colours::white);

    masterVolumeLabel.setJustificationType(juce::Justification::centredRight);
    masterVolumeLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    masterVolumeSlider.setRange(0.0, 100.0, 1.0);
    masterVolumeSlider.setTextValueSuffix(" %");
    masterVolumeSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    masterVolumeSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 22);
    masterVolumeSlider.setMouseClickGrabsKeyboardFocus(false);
    masterVolumeSlider.onValueChange = [this] { handleMasterVolumeSliderChanged(); };
    masterMuteButton.setClickingTogglesState(true);
    masterMuteButton.setMouseClickGrabsKeyboardFocus(false);
    masterMuteButton.onClick = [this] { toggleMasterMute(); };
    refreshMasterVolumeControls();

    autoVolumeTargetLabel.setJustificationType(juce::Justification::centredRight);
    autoVolumeTargetLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    autoVolumeTargetSlider.setRange(LoudnessAnalyzer::minTargetLufs, LoudnessAnalyzer::maxTargetLufs, 0.5);
    autoVolumeTargetSlider.setTextValueSuffix(" LUFS");
    autoVolumeTargetSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    autoVolumeTargetSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 84, 22);
    autoVolumeTargetSlider.setMouseClickGrabsKeyboardFocus(false);
    autoVolumeTargetSlider.onValueChange = [this] { handleAutoVolumeTargetChanged(); };

    autoVolumeToggle.onClick = [this] { applyAutoVolumeEnabled(autoVolumeToggle.getToggleState()); };
    settingsAutoVolumeToggle.onClick = [this] { applyAutoVolumeEnabled(settingsAutoVolumeToggle.getToggleState()); };
    refreshAutoVolumeControls();

    goButton.onClick = [this] { goCue(); };
    playButton.onClick = [this] { playSelectedCue(); };
    stopButton.onClick = [this] { stopSelectedCue(); };
    stopAllButton.onClick = [this] { stopAllCues(); };
    fadeInButton.onClick = [this] { fadeInSelectedCue(); };
    fadeOutButton.onClick = [this] { fadeOutSelectedCue(); };
    applyFadeButton.onClick = [this] { applyFadeTimesToAllCues(); };
    previousSongButton.onClick = [this] { playAdjacentSong(-1); };
    nextSongButton.onClick = [this] { playAdjacentSong(1); };
    addCueButton.onClick = [this] { addCueFromFileChooser(); };
    addFolderButton.onClick = [this] { addCuesFromFolderChooser(); };
    addEmptyCueButton.onClick = [this] { addEmptyCue(); };
    removeCueButton.onClick = [this] { removeSelectedCue(); };
    openButton.onClick = [this] { openProject(); };
    saveButton.onClick = [this] { saveProject(); };
    settingsButton.onClick = [this] { showAppSettings(); };
    networkSyncButton.onClick = [this] { showNetworkSyncDialog(); };
    settingsNetworkSyncButton.onClick = [this] { showNetworkSyncDialog(); };
    audioSettingsButton.onClick = [this] { AudioSettingsDialog::show(audioEngine.getDeviceManager()); };
    keyMappingsButton.onClick = [this] { showKeyMappingsEditor(); };
    randomToggle.onClick = [this] { applyRandomPlaybackEnabled(randomToggle.getToggleState()); };
    interruptButton.onClick = [this] { playForcedInterrupt(); };
    interruptSettingsButton.onClick = [this] { showInterruptSettings(); };
    outputPairCombo.onChange = [this]
    {
        if (updatingOutputPairSelector)
            return;

        auto pairIndex = outputPairCombo.getSelectedId() - 1;
        auto errorMessage = audioEngine.setActiveOutputChannelPair(pairIndex);

        if (errorMessage.isNotEmpty())
        {
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::WarningIcon,
                utf8Text("出力チャンネル"),
                utf8Text("出力チャンネルを切り替えられませんでした。\n") + errorMessage);
        }

        audioEngine.saveDeviceState();
        refreshOutputPairSelector();
    };

    // ボタンをクリックしてもキーボードフォーカスを奪わないようにする
    // (クリック直後でもSpaceキー等のショートカットが常に効くようにするため)
    for (auto* button : { &goButton, &playButton, &stopButton, &stopAllButton,
                          &previousSongButton, &nextSongButton,
                          &addCueButton, &addFolderButton, &addEmptyCueButton, &removeCueButton,
                          &openButton, &saveButton, &settingsButton,
                          &networkSyncButton, &settingsNetworkSyncButton,
                          &interruptButton, &interruptSettingsButton,
                          &fadeInButton, &fadeOutButton, &applyFadeButton,
                          &audioSettingsButton, &keyMappingsButton,
                          &masterMuteButton })
    {
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    randomToggle.setMouseClickGrabsKeyboardFocus(false);
    autoVolumeToggle.setMouseClickGrabsKeyboardFocus(false);
    settingsAutoVolumeToggle.setMouseClickGrabsKeyboardFocus(false);
    outputPairCombo.setMouseClickGrabsKeyboardFocus(false);

    cueListComponent.onCuePlayRequested = [this](int index)
    {
        playCueAtIndex(index);
    };

    audioEngine.onCueFinished = [this](const juce::String& cueId, bool stoppedManually)
    {
        handleCueFinished(cueId, stoppedManually);
    };

    // キーボードショートカット(コマンド)の登録と、保存済みキー割り当ての読み込み
    commandManager.registerAllCommandsForTarget(this);
    commandManager.setFirstCommandTarget(this);
    loadKeyMappings();
    addKeyListener(commandManager.getKeyMappings());
    commandManager.getKeyMappings()->addChangeListener(this);
    cueList.addChangeListener(this);
    loudnessCache.addChangeListener(this);
    audioEngine.getDeviceManager().addChangeListener(this);
    refreshInterruptStatus();
    refreshOutputPairSelector();
    refreshNowPlayingLabel();
    refreshTotalDurationLabel();

    networkSyncManager.onRemoteCommand = [this](const NetworkSyncManager::RemoteCommand& cmd)
    {
        handleRemoteCommand(cmd);
    };
    networkSyncManager.onFollowerSyncEvent = [this](const NetworkSyncManager::SyncEvent& ev)
    {
        handleFollowerSyncEvent(ev);
    };
    networkSyncManager.onStatusChanged = [this]
    {
        handleNetworkSyncStatusChanged();
    };
    networkSyncManager.loadSettings();
    refreshNetworkSyncButton();
    publishNetworkSnapshot();

    startTimerHz(4);

    setWantsKeyboardFocus(true);
    setSize(1320, 776);
}

MainComponent::~MainComponent()
{
    stopTimer();
    networkSyncManager.stop();
    networkSyncWindow.reset();
    audioEngine.getDeviceManager().removeChangeListener(this);
    loudnessCache.removeChangeListener(this);
    cueList.removeChangeListener(this);
    commandManager.getKeyMappings()->removeChangeListener(this);
    audioEngine.saveMasterVolumeSettings();
    audioEngine.saveAutoVolumeSettings();
    saveKeyMappings();
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff232323));
}

void MainComponent::paintOverChildren(juce::Graphics& g)
{
    auto drawStatusBar = [&g](const juce::Label& label, juce::Colour backgroundColour)
    {
        auto bar = label.getBounds();
        g.setColour(backgroundColour);
        g.fillRect(bar);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(16.0f));
        g.drawText(label.getText(), bar.reduced(8, 0), juce::Justification::centredLeft, true);
    };

    auto nowPlayingBar = nowPlayingLabel.getBounds();
    g.setColour(juce::Colour(0xff143024));
    g.fillRect(nowPlayingBar);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(16.0f));

    auto nowPlayingTextArea = nowPlayingBar.reduced(8, 0);

    if (playbackTimeText.isNotEmpty())
    {
        auto timeWidth = juce::GlyphArrangement::getStringWidthInt(
            juce::Font(juce::FontOptions(16.0f)), playbackTimeText) + 12;
        auto timeArea = nowPlayingTextArea.removeFromRight(timeWidth);
        g.drawText(playbackTimeText, timeArea, juce::Justification::centredRight, true);
        nowPlayingTextArea.removeFromRight(16);
    }

    g.drawText(nowPlayingLabel.getText(), nowPlayingTextArea, juce::Justification::centredLeft, true);
    drawStatusBar(totalDurationLabel, juce::Colour(0xff1a1a1a));

    if (fileDragActive)
    {
        g.setColour(juce::Colours::orange);
        g.drawRect(getLocalBounds(), 3);
    }
}

bool MainComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    return AudioFileDrop::dragContainsAudio(files);
}

void MainComponent::fileDragEnter(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(files, x, y);

    if (fileDragActive)
        return;

    fileDragActive = true;
    repaint();
}

void MainComponent::fileDragExit(const juce::StringArray& files)
{
    juce::ignoreUnused(files);

    if (!fileDragActive)
        return;

    fileDragActive = false;
    repaint();
}

void MainComponent::filesDropped(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(x, y);
    fileDragActive = false;
    repaint();

    auto media = AudioFileDrop::collectMediaFromPaths(files);
    if (media.isEmpty())
    {
        AudioFileDrop::notifyNoSupportedAudio("MainComponent::filesDropped", files);
        return;
    }

    auto insertIndex = cueList.getNumCues();
    auto result = AudioFileDrop::applyCollectedMedia(
        cueList, media, insertIndex, media.includedDirectory, "MainComponent::filesDropped");

    if (media.includedDirectory && result.insertedCueCount == 0 && !result.interruptUpdated)
        AudioFileDrop::notifyAlreadyRegistered("MainComponent::filesDropped", files, utf8Text("音源のドロップ"));
}

void MainComponent::resized()
{
    auto area = getLocalBounds().reduced(8);

    auto toolbar = area.removeFromTop(36);
    goButton.setBounds(toolbar.removeFromLeft(60));
    toolbar.removeFromLeft(4);
    playButton.setBounds(toolbar.removeFromLeft(64));
    toolbar.removeFromLeft(4);
    stopButton.setBounds(toolbar.removeFromLeft(64));
    toolbar.removeFromLeft(4);
    stopAllButton.setBounds(toolbar.removeFromLeft(76));
    toolbar.removeFromLeft(8);
    previousSongButton.setBounds(toolbar.removeFromLeft(84));
    toolbar.removeFromLeft(4);
    nextSongButton.setBounds(toolbar.removeFromLeft(84));
    toolbar.removeFromLeft(12);
    addCueButton.setBounds(toolbar.removeFromLeft(92));
    toolbar.removeFromLeft(4);
    addFolderButton.setBounds(toolbar.removeFromLeft(104));
    toolbar.removeFromLeft(4);
    addEmptyCueButton.setBounds(toolbar.removeFromLeft(100));
    toolbar.removeFromLeft(4);
    removeCueButton.setBounds(toolbar.removeFromLeft(92));
    toolbar.removeFromLeft(12);
    openButton.setBounds(toolbar.removeFromLeft(60));
    toolbar.removeFromLeft(4);
    saveButton.setBounds(toolbar.removeFromLeft(72));
    toolbar.removeFromLeft(8);
    settingsButton.setBounds(toolbar.removeFromLeft(72));
    networkSyncButton.setBounds(toolbar.removeFromRight(136));

    area.removeFromTop(4);

    auto secondRow = area.removeFromTop(32);
    randomToggle.setBounds(secondRow.removeFromLeft(110));
    secondRow.removeFromLeft(4);
    autoVolumeToggle.setBounds(secondRow.removeFromLeft(126));
    secondRow.removeFromLeft(8);
    interruptButton.setBounds(secondRow.removeFromLeft(88));
    secondRow.removeFromLeft(12);
    fadeInButton.setBounds(secondRow.removeFromLeft(156));
    secondRow.removeFromLeft(4);
    fadeOutButton.setBounds(secondRow.removeFromLeft(176));
    secondRow.removeFromLeft(12);

    auto muteBounds = secondRow.removeFromRight(88);
    secondRow.removeFromRight(4);
    auto volumeSliderBounds = secondRow.removeFromRight(180);
    secondRow.removeFromRight(4);
    auto volumeLabelBounds = secondRow.removeFromRight(40);
    secondRow.removeFromRight(8);
    masterMuteButton.setBounds(muteBounds);
    masterVolumeSlider.setBounds(volumeSliderBounds);
    masterVolumeLabel.setBounds(volumeLabelBounds);
    interruptStatusLabel.setBounds(secondRow);

    area.removeFromTop(8);

    auto totalBar = area.removeFromBottom(28);
    totalDurationLabel.setBounds(totalBar);
    area.removeFromBottom(4);
    auto nowPlayingBar = area.removeFromBottom(32);
    nowPlayingLabel.setBounds(nowPlayingBar);
    area.removeFromBottom(6);

    auto editorArea = area.removeFromRight(360);
    area.removeFromRight(8);

    cueListComponent.setBounds(area);
    cueEditorPanel.setBounds(editorArea);
}

//==============================================================================
// キーボードショートカット(コマンド)関連

juce::ApplicationCommandTarget* MainComponent::getNextCommandTarget()
{
    return nullptr;
}

void MainComponent::getAllCommands(juce::Array<juce::CommandID>& commands)
{
    commands.addArray({ commandGoCue,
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
                        commandShowNetworkSync });
}

void MainComponent::getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& result)
{
    auto playbackCategory = utf8Text("再生");
    auto cueCategory = utf8Text("キュー");
    auto projectCategory = utf8Text("プロジェクト");
    auto settingsCategory = utf8Text("設定");

    switch (commandID)
    {
        case commandGoCue:
            result.setInfo(utf8Text("Go(選択キューを再生して次へ)"),
                           utf8Text("選択中のキューを再生し、選択を次のキューへ進めます"),
                           playbackCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::spaceKey, juce::ModifierKeys());
            break;

        case commandPlaySelectedCue:
            result.setInfo(utf8Text("選択キューを再生"),
                           utf8Text("選択中のキューを再生します(ランダムON時は選択中以外の曲を再生します)"),
                           playbackCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::returnKey, juce::ModifierKeys());
            break;

        case commandStopSelectedCue:
            result.setInfo(utf8Text("選択キューを停止"),
                           utf8Text("選択中のキューをフェードアウトして停止します"),
                           playbackCategory, 0);
            result.addDefaultKeypress('s', juce::ModifierKeys());
            break;

        case commandStopAllCues:
            result.setInfo(utf8Text("全停止"),
                           utf8Text("再生中のすべてのキューをフェードアウトして停止します"),
                           playbackCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::escapeKey, juce::ModifierKeys());
            break;

        case commandAddCueFromFile:
            result.setInfo(utf8Text("キュー追加(ファイル選択)"),
                           utf8Text("オーディオファイルを選択してキューを追加します"),
                           cueCategory, 0);
            result.addDefaultKeypress('n', juce::ModifierKeys::commandModifier);
            break;

        case commandAddCuesFromFolder:
            result.setInfo(utf8Text("フォルダ追加"),
                           utf8Text("フォルダ内の音源をキューへ追加し、「割り込み」サブフォルダがあれば強制割り込み曲として設定します"),
                           cueCategory, 0);
            result.addDefaultKeypress('f', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
            break;

        case commandAddEmptyCue:
            result.setInfo(utf8Text("空キュー追加"),
                           utf8Text("ファイル未設定の空キュー(待機キュー)を追加します"),
                           cueCategory, 0);
            result.addDefaultKeypress('n', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
            break;

        case commandRemoveSelectedCue:
            result.setInfo(utf8Text("キュー削除"),
                           utf8Text("選択中のキューを削除します"),
                           cueCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::deleteKey, juce::ModifierKeys());
            result.addDefaultKeypress(juce::KeyPress::backspaceKey, juce::ModifierKeys());
            break;

        case commandSelectPreviousCue:
            result.setInfo(utf8Text("前のキューを選択"),
                           utf8Text("選択を1つ上のキューへ移動します"),
                           cueCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::upKey, juce::ModifierKeys());
            break;

        case commandSelectNextCue:
            result.setInfo(utf8Text("次のキューを選択"),
                           utf8Text("選択を1つ下のキューへ移動します"),
                           cueCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::downKey, juce::ModifierKeys());
            break;

        case commandOpenProject:
            result.setInfo(utf8Text("プロジェクトを開く"),
                           utf8Text("保存済みのプロジェクトファイルを開きます"),
                           projectCategory, 0);
            result.addDefaultKeypress('o', juce::ModifierKeys::commandModifier);
            break;

        case commandSaveProject:
            result.setInfo(utf8Text("プロジェクトを保存"),
                           utf8Text("現在のキューリストをプロジェクトファイルへ保存します"),
                           projectCategory, 0);
            result.addDefaultKeypress('s', juce::ModifierKeys::commandModifier);
            break;

        case commandShowAudioSettings:
            result.setInfo(utf8Text("オーディオ設定を開く"),
                           utf8Text("オーディオデバイスの設定画面を開きます"),
                           settingsCategory, 0);
            break;

        case commandShowKeyMappings:
            result.setInfo(utf8Text("ショートカット設定を開く"),
                           utf8Text("キーボードショートカットの割り当て画面を開きます"),
                           settingsCategory, 0);
            result.addDefaultKeypress('k', juce::ModifierKeys::commandModifier);
            break;

        case commandToggleRandomPlayback:
            result.setInfo(utf8Text("ランダム再生の切替"),
                           utf8Text("再生開始や自動継続の行き先を、選択中以外の未再生キューから無作為に選びます"),
                           playbackCategory, 0);
            result.addDefaultKeypress('r', juce::ModifierKeys());
            break;

        case commandPlayForcedInterrupt:
            result.setInfo(utf8Text("強制割り込み"),
                           utf8Text("再生中のキューをフェードアウトし、設定した割り込み曲を再生します"),
                           playbackCategory, 0);
            result.addDefaultKeypress('i', juce::ModifierKeys());
            break;

        case commandShowInterruptSettings:
            result.setInfo(utf8Text("強制割り込みの設定"),
                           utf8Text("割り込み曲を、キューまたはキュー外のファイルから設定します"),
                           settingsCategory, 0);
            break;

        case commandPlayPreviousSong:
            result.setInfo(utf8Text("前の曲"),
                           utf8Text("再生中の曲を止めて、1つ前の曲を再生します。ランダム中は再生した順に戻ります"),
                           playbackCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::leftKey, juce::ModifierKeys());
            result.setActive(canPlayAdjacentSong(-1));
            break;

        case commandPlayNextSong:
            result.setInfo(utf8Text("次の曲"),
                           utf8Text("再生中の曲を止めて、次の曲を再生します。ランダム中は別の曲を無作為に再生します"),
                           playbackCategory, 0);
            result.addDefaultKeypress(juce::KeyPress::rightKey, juce::ModifierKeys());
            result.setActive(canPlayAdjacentSong(1));
            break;

        case commandToggleAutoVolume:
            result.setInfo(utf8Text("自動音量揃えの切替"),
                           utf8Text("各ファイルの音量をラウドネス基準で自動で揃える機能のON/OFFを切り替えます"),
                           playbackCategory, 0);
            break;

        case commandShowNetworkSync:
            result.setInfo(utf8Text("リモート操作 / ネットワーク同期を開く"),
                           utf8Text("スマホからの操作や複数PC間同期の設定画面を開きます"),
                           settingsCategory, 0);
            break;

        default:
            break;
    }
}

bool MainComponent::perform(const InvocationInfo& info)
{
    switch (info.commandID)
    {
        case commandGoCue:             goCue();                  return true;
        case commandPlaySelectedCue:   playSelectedCue();        return true;
        case commandStopSelectedCue:   stopSelectedCue();        return true;
        case commandStopAllCues:       stopAllCues();            return true;
        case commandAddCueFromFile:    addCueFromFileChooser();    return true;
        case commandAddCuesFromFolder: addCuesFromFolderChooser(); return true;
        case commandAddEmptyCue:       addEmptyCue();              return true;
        case commandRemoveSelectedCue: removeSelectedCue();      return true;
        case commandSelectPreviousCue: selectAdjacentCue(-1);    return true;
        case commandSelectNextCue:     selectAdjacentCue(1);     return true;
        case commandOpenProject:       openProject();            return true;
        case commandSaveProject:       saveProject();            return true;
        case commandShowAudioSettings: AudioSettingsDialog::show(audioEngine.getDeviceManager()); return true;
        case commandShowKeyMappings:   showKeyMappingsEditor();  return true;
        case commandToggleRandomPlayback:
            applyRandomPlaybackEnabled(!cueList.isRandomPlaybackEnabled());
            return true;
        case commandPlayForcedInterrupt:  playForcedInterrupt();  return true;
        case commandShowInterruptSettings: showInterruptSettings(); return true;
        case commandPlayPreviousSong:     playAdjacentSong(-1);  return true;
        case commandPlayNextSong:         playAdjacentSong(1);   return true;
        case commandToggleAutoVolume:
            applyAutoVolumeEnabled(!audioEngine.isAutoVolumeEnabled());
            return true;
        case commandShowNetworkSync:
            showNetworkSyncDialog();
            return true;
        default:                       break;
    }

    return false;
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &cueList)
    {
        randomToggle.setToggleState(cueList.isRandomPlaybackEnabled(), juce::dontSendNotification);
        prunePlayedCueIds();
        refreshInterruptStatus();
        refreshNowPlayingLabel();
        scheduleLoudnessAnalysisForAllCues();
        refreshTotalDurationLabel();
        return;
    }

    if (source == &loudnessCache)
    {
        applyAutoVolumeToPlayingVoices();
        cueListComponent.refreshLoudnessDisplay();
        cueEditorPanel.refreshLoudnessInfo();
        refreshTotalDurationLabel();
        return;
    }

    if (source == &audioEngine.getDeviceManager())
    {
        juce::Component::SafePointer<MainComponent> safeThis(this);
        juce::MessageManager::callAsync([safeThis]
        {
            if (safeThis == nullptr)
                return;

            safeThis->audioEngine.saveDeviceState();
            safeThis->refreshOutputPairSelector();
        });
        return;
    }

    // キー割り当てが変更されたら、その場でファイルへ保存する
    if (source == commandManager.getKeyMappings())
        saveKeyMappings();
}

void MainComponent::showKeyMappingsEditor()
{
    auto editor = std::make_unique<juce::KeyMappingEditorComponent>(*commandManager.getKeyMappings(), true);
    editor->setSize(480, 480);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(editor.release());
    options.dialogTitle = utf8Text("キーボードショートカット設定");
    options.dialogBackgroundColour = juce::Colour(0xff2a2a2a);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;

    options.launchAsync();
}

juce::File MainComponent::getKeyMappingsFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
               .getChildFile("CueStage")
               .getChildFile("keyMappings.xml");
}

void MainComponent::loadKeyMappings()
{
    auto file = getKeyMappingsFile();

    if (!file.existsAsFile())
        return;

    if (auto xml = juce::parseXML(file))
        commandManager.getKeyMappings()->restoreFromXml(*xml);
    else
        juce::Logger::writeToLog(utf8Text("MainComponent::loadKeyMappings: ショートカット設定の読み込みに失敗しました。filePath=")
                                 + file.getFullPathName());
}

void MainComponent::saveKeyMappings()
{
    auto file = getKeyMappingsFile();

    if (auto xml = commandManager.getKeyMappings()->createXml(true))
    {
        file.getParentDirectory().createDirectory();

        if (!xml->writeTo(file))
            juce::Logger::writeToLog(utf8Text("MainComponent::saveKeyMappings: ショートカット設定の保存に失敗しました。filePath=")
                                     + file.getFullPathName());
    }
}

void MainComponent::refreshMasterVolumeControls()
{
    masterVolumeSlider.setValue(audioEngine.getMasterVolumePercent(), juce::dontSendNotification);
    masterMuteButton.setToggleState(audioEngine.isMasterMuted(), juce::dontSendNotification);
    masterMuteButton.setButtonText(audioEngine.isMasterMuted() ? utf8Text("解除") : utf8Text("ミュート"));
}

void MainComponent::handleMasterVolumeSliderChanged()
{
    audioEngine.setMasterVolumePercent(masterVolumeSlider.getValue());

    if (audioEngine.isMasterMuted() && masterVolumeSlider.getValue() > 0.0)
        audioEngine.setMasterMuted(false);

    refreshMasterVolumeControls();
    audioEngine.saveMasterVolumeSettings();

    NetworkSyncManager::SyncEvent ev;
    ev.action = "set_master_volume";
    ev.doubleValue = audioEngine.getMasterVolumePercent();
    broadcastHostSyncEvent(ev);
    publishNetworkSnapshot();
}

void MainComponent::toggleMasterMute()
{
    audioEngine.setMasterMuted(masterMuteButton.getToggleState());
    refreshMasterVolumeControls();
    audioEngine.saveMasterVolumeSettings();

    NetworkSyncManager::SyncEvent ev;
    ev.action = "set_master_mute";
    ev.boolValue = audioEngine.isMasterMuted();
    broadcastHostSyncEvent(ev);
    publishNetworkSnapshot();
}

void MainComponent::refreshAutoVolumeControls()
{
    auto enabled = audioEngine.isAutoVolumeEnabled();
    autoVolumeToggle.setToggleState(enabled, juce::dontSendNotification);
    settingsAutoVolumeToggle.setToggleState(enabled, juce::dontSendNotification);
    autoVolumeTargetSlider.setValue(audioEngine.getAutoVolumeTargetLufs(), juce::dontSendNotification);
}

void MainComponent::applyAutoVolumeEnabled(bool shouldEnable)
{
    audioEngine.setAutoVolumeEnabled(shouldEnable);
    refreshAutoVolumeControls();
    audioEngine.saveAutoVolumeSettings();
    applyAutoVolumeToPlayingVoices();
    cueListComponent.refreshLoudnessDisplay();
    cueEditorPanel.refreshLoudnessInfo();
    refreshTotalDurationLabel();

    NetworkSyncManager::SyncEvent ev;
    ev.action = "set_auto_volume";
    ev.boolValue = shouldEnable;
    broadcastHostSyncEvent(ev);
    publishNetworkSnapshot();
}

void MainComponent::handleAutoVolumeTargetChanged()
{
    audioEngine.setAutoVolumeTargetLufs(autoVolumeTargetSlider.getValue());
    audioEngine.saveAutoVolumeSettings();
    applyAutoVolumeToPlayingVoices();
    cueListComponent.refreshLoudnessDisplay();
    cueEditorPanel.refreshLoudnessInfo();
}

void MainComponent::applyAutoVolumeToPlayingVoices()
{
    auto enabled = audioEngine.isAutoVolumeEnabled();
    auto targetLufs = audioEngine.getAutoVolumeTargetLufs();

    audioEngine.updatePlayingAutoGainForAllVoices([this, enabled, targetLufs](const juce::File& file)
    {
        return loudnessCache.computeEffectiveGain(file, enabled, targetLufs).gainDecibels;
    });
}

void MainComponent::scheduleLoudnessAnalysisForAllCues()
{
    juce::Array<juce::File> filesToAnalyze;

    for (int index = 0; index < cueList.getNumCues(); ++index)
    {
        const auto& file = cueList.getCue(index).audioFile;
        if (file.existsAsFile())
            filesToAnalyze.addIfNotAlreadyThere(file);
    }

    if (cueList.getInterruptSourceKind() == CueList::InterruptSourceKind::file)
    {
        const auto& interruptFile = cueList.getInterruptFile();
        if (interruptFile.existsAsFile())
            filesToAnalyze.addIfNotAlreadyThere(interruptFile);
    }

    if (!filesToAnalyze.isEmpty())
    {
        loudnessCache.requestAnalysis(filesToAnalyze);
        cueListComponent.refreshLoudnessDisplay();
        cueEditorPanel.refreshLoudnessInfo();
    }
}

void MainComponent::refreshTotalDurationLabel()
{
    auto text = cueListComponent.getTotalDurationText();
    auto pendingCount = loudnessCache.getPendingCount();

    if (pendingCount > 0)
        text += utf8Text("    |    音量解析中 (残り ") + juce::String(pendingCount) + utf8Text(" 件)...");

    totalDurationLabel.setText(text, juce::dontSendNotification);
    repaint(totalDurationLabel.getBounds());
}

//==============================================================================
// キュー操作・再生関連

void MainComponent::addCueFromFileChooser()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("オーディオファイルを選択"),
        juce::File(),
        AudioFileDrop::chooserPattern());

    auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems;

    activeFileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser)
    {
        juce::Array<juce::File> audioFiles;

        for (auto& file : chooser.getResults())
            if (AudioFileDrop::isSupportedAudioFile(file))
                audioFiles.add(file);

        if (audioFiles.isEmpty())
            return;

        auto insertIndex = cueList.getNumCues();
        AudioFileDrop::insertAudioCues(cueList, audioFiles, insertIndex);
        cueList.setSelectedIndex(insertIndex);
        cueList.sendChangeMessage();
    });
}

void MainComponent::addCuesFromFolderChooser()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("オーディオフォルダを選択"),
        lastAddedFolder);

    auto chooserFlags = juce::FileBrowserComponent::openMode
        | juce::FileBrowserComponent::canSelectDirectories;

    activeFileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser)
    {
        auto folder = chooser.getResult();
        if (folder == juce::File() || !folder.isDirectory())
            return;

        lastAddedFolder = folder;

        auto media = AudioFileDrop::collectMediaFromDirectory(folder);
        if (media.isEmpty())
        {
            AudioFileDrop::notifyNoSupportedAudio(
                "MainComponent::addCuesFromFolderChooser",
                juce::StringArray { folder.getFullPathName() },
                utf8Text("フォルダの追加"));
            return;
        }

        auto insertIndex = cueList.getNumCues();
        auto result = AudioFileDrop::applyCollectedMedia(
            cueList, media, insertIndex, true, "MainComponent::addCuesFromFolderChooser");

        if (result.insertedCueCount == 0 && !result.interruptUpdated)
        {
            AudioFileDrop::notifyAlreadyRegistered(
                "MainComponent::addCuesFromFolderChooser",
                juce::StringArray { folder.getFullPathName() },
                utf8Text("フォルダの追加"));
        }
    });
}

void MainComponent::addEmptyCue()
{
    // オーディオファイルが未設定のキューを追加する。
    // このままGoすると「待機時間(秒)」ぶんだけ待機する待機キューとして動作し、
    // ファイルは後からキュー編集パネルの「選択...」ボタンで割り当てられる。
    Cue newCue;
    newCue.name = utf8Text("待機");
    newCue.cueNumber = juce::String(cueList.getNumCues() + 1);
    newCue.waitSeconds = 3.0;

    auto insertedIndex = cueList.addCue(newCue);
    cueList.setSelectedIndex(insertedIndex);
    cueList.sendChangeMessage();
}

void MainComponent::removeSelectedCue()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        cueList.removeCue(selectedIndex);
        cueList.sendChangeMessage();
    }
}

bool MainComponent::startCuePlayback(const Cue& cue, double startPositionSeconds, bool notifyOnFailure, bool countInRandomCycle,
                                    double fadeInOverrideSeconds, bool selectPlayingCue)
{
    if (cue.audioFile != juce::File())
        loudnessCache.requestAnalysis(cue.audioFile);

    auto autoGainDecibels = loudnessCache.computeEffectiveGain(
        cue.audioFile,
        audioEngine.isAutoVolumeEnabled(),
        audioEngine.getAutoVolumeTargetLufs()).gainDecibels;

    if (audioEngine.playCue(cue, startPositionSeconds, fadeInOverrideSeconds, autoGainDecibels))
    {
        if (countInRandomCycle && cueList.isRandomPlaybackEnabled())
        {
            playedCueIdsThisCycle.addIfNotAlreadyThere(cue.id);
            lastRandomCueId = cue.id;
        }

        latestStartedCueId = cue.id;
        recordRandomHistory(cue.id);

        if (selectPlayingCue)
        {
            auto cueIndex = findCueIndexById(cue.id);
            if (juce::isPositiveAndBelow(cueIndex, cueList.getNumCues()))
            {
                if (cueList.getSelectedIndex() != cueIndex)
                {
                    cueList.setSelectedIndex(cueIndex);
                    cueList.sendChangeMessage();
                }
                else
                {
                    cueListComponent.ensureSelectedRowHighlighted();
                }
            }
        }

        refreshNowPlayingLabel();

        NetworkSyncManager::SyncEvent ev;
        ev.action = "play_cue";
        ev.cueId = cue.id;
        ev.cueNumber = cue.cueNumber;
        ev.cueName = cue.name;
        ev.startPositionSeconds = startPositionSeconds;
        ev.fadeSeconds = fadeInOverrideSeconds;
        broadcastHostSyncEvent(ev);
        return true;
    }

    juce::Logger::writeToLog(
        utf8Text("MainComponent::startCuePlayback: キューの再生に失敗しました。")
        + " cueId=" + cue.id
        + ", cueName=" + cue.name
        + ", filePath=" + cue.audioFile.getFullPathName()
        + ", startPositionSeconds=" + juce::String(startPositionSeconds, 3));

    if (notifyOnFailure)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            utf8Text("再生エラー"),
            utf8Text("キューの再生に失敗しました。オーディオファイルが存在し、対応形式か確認してください。\nキュー名: ") + cue.name
                + utf8Text("\nファイル: ") + cue.audioFile.getFullPathName());
    }

    return false;
}

void MainComponent::goCue()
{
    if (cueList.getNumCues() <= 0)
        return;

    if (cueList.isRandomPlaybackEnabled())
    {
        playRandomCue(true);
        return;
    }

    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    if (!startCuePlayback(cueList.getCue(selectedIndex), 0.0, true, false, -1.0, false))
        return;

    if (selectedIndex + 1 < cueList.getNumCues())
        cueList.setSelectedIndex(selectedIndex + 1);

    cueList.sendChangeMessage();
}

void MainComponent::playSelectedCue()
{
    if (cueList.isRandomPlaybackEnabled())
    {
        playRandomCue(true);
        return;
    }

    playCueAtIndex(cueList.getSelectedIndex());
}

bool MainComponent::playCueAtIndex(int index)
{
    if (!juce::isPositiveAndBelow(index, cueList.getNumCues()))
        return false;

    return startCuePlayback(cueList.getCue(index), 0.0, true, true);
}

int MainComponent::pickRandomUnplayedCueIndex(int excludedIndex, const juce::Array<int>& attemptedIndexes)
{
    const auto numCues = cueList.getNumCues();
    juce::Array<int> candidates;

    for (int index = 0; index < numCues; ++index)
    {
        if (index == excludedIndex || attemptedIndexes.contains(index))
            continue;

        if (!playedCueIdsThisCycle.contains(cueList.getCue(index).id))
            candidates.add(index);
    }

    if (candidates.isEmpty())
    {
        playedCueIdsThisCycle.clear();

        for (int index = 0; index < numCues; ++index)
        {
            if (index == excludedIndex || attemptedIndexes.contains(index))
                continue;

            if (cueList.getCue(index).id == lastRandomCueId)
                continue;

            candidates.add(index);
        }
    }

    if (candidates.isEmpty())
    {
        for (int index = 0; index < numCues; ++index)
        {
            if (index == excludedIndex || attemptedIndexes.contains(index))
                continue;

            candidates.add(index);
        }
    }

    if (candidates.isEmpty())
        return -1;

    return candidates[randomGenerator.nextInt(candidates.size())];
}

bool MainComponent::playRandomCue(bool excludeSelectedCue, double fadeInOverrideSeconds)
{
    const auto numCues = cueList.getNumCues();
    if (numCues <= 0)
        return false;

    auto selectedIndex = cueList.getSelectedIndex();
    auto excludedIndex = (excludeSelectedCue && numCues > 1 && juce::isPositiveAndBelow(selectedIndex, numCues))
        ? selectedIndex
        : -1;

    auto attemptCount = excludedIndex >= 0 ? numCues - 1 : numCues;
    juce::Array<int> attemptedIndexes;

    for (int attempt = 0; attempt < attemptCount; ++attempt)
    {
        auto index = pickRandomUnplayedCueIndex(excludedIndex, attemptedIndexes);

        if (!juce::isPositiveAndBelow(index, numCues))
        {
            juce::Logger::writeToLog(
                utf8Text("MainComponent::playRandomCue: 再生できるキューがありません。numCues=")
                + juce::String(numCues));
            return false;
        }

        attemptedIndexes.add(index);
        const auto& cue = cueList.getCue(index);
        auto isLastAttempt = attempt == attemptCount - 1;

        if (!startCuePlayback(cue, 0.0, isLastAttempt, true, fadeInOverrideSeconds))
        {
            playedCueIdsThisCycle.addIfNotAlreadyThere(cue.id);
            continue;
        }

        return true;
    }

    return false;
}

void MainComponent::applyRandomPlaybackEnabled(bool shouldEnable)
{
    cueList.setRandomPlaybackEnabled(shouldEnable);
    randomToggle.setToggleState(shouldEnable, juce::dontSendNotification);

    playedCueIdsThisCycle.clear();
    lastRandomCueId.clear();
    randomPlaybackHistory.clear();
    randomHistoryPosition = -1;

    if (shouldEnable
        && latestStartedCueId.isNotEmpty()
        && audioEngine.isCuePlaying(latestStartedCueId)
        && findCueIndexById(latestStartedCueId) >= 0)
    {
        playedCueIdsThisCycle.add(latestStartedCueId);
        lastRandomCueId = latestStartedCueId;
        randomPlaybackHistory.add(latestStartedCueId);
        randomHistoryPosition = 0;
    }

    refreshNowPlayingLabel();

    NetworkSyncManager::SyncEvent ev;
    ev.action = "set_random";
    ev.boolValue = shouldEnable;
    broadcastHostSyncEvent(ev);
}

void MainComponent::stopSelectedCue()
{
    if (interruptSession.active)
    {
        audioEngine.stopCue(interruptSession.playbackCueId, true);
        NetworkSyncManager::SyncEvent ev;
        ev.action = "stop_cue";
        ev.cueId = interruptSession.playbackCueId;
        broadcastHostSyncEvent(ev);
        publishNetworkSnapshot();
        return;
    }

    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    const auto& cue = cueList.getCue(selectedIndex);
    audioEngine.stopCue(cue.id, true);

    NetworkSyncManager::SyncEvent ev;
    ev.action = "stop_cue";
    ev.cueId = cue.id;
    ev.cueNumber = cue.cueNumber;
    ev.cueName = cue.name;
    broadcastHostSyncEvent(ev);
    publishNetworkSnapshot();
}

void MainComponent::fadeInSelectedCue()
{
    auto fadeSeconds = toolbarFadeInSlider.getValue();
    auto selectedIndex = cueList.getSelectedIndex();

    if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        const auto& cue = cueList.getCue(selectedIndex);

        if (audioEngine.isCuePlaying(cue.id))
        {
            audioEngine.fadeInPlayingCue(cue.id, fadeSeconds);
            NetworkSyncManager::SyncEvent ev;
            ev.action = "fade_in_cue";
            ev.cueId = cue.id;
            ev.cueNumber = cue.cueNumber;
            ev.cueName = cue.name;
            ev.fadeSeconds = fadeSeconds;
            broadcastHostSyncEvent(ev);
            return;
        }
    }

    if (cueList.isRandomPlaybackEnabled())
    {
        if (cueList.getNumCues() <= 0)
        {
            juce::Logger::writeToLog(utf8Text("MainComponent::fadeInSelectedCue: 再生できるキューがありません。"));
            return;
        }

        playRandomCue(true, fadeSeconds);
        return;
    }

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        juce::Logger::writeToLog(utf8Text("MainComponent::fadeInSelectedCue: 選択中のキューがありません。"));
        return;
    }

    startCuePlayback(cueList.getCue(selectedIndex), 0.0, true, true, fadeSeconds);
}

void MainComponent::fadeOutSelectedCue()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        juce::Logger::writeToLog(utf8Text("MainComponent::fadeOutSelectedCue: 選択中のキューがありません。"));
        return;
    }

    const auto& cue = cueList.getCue(selectedIndex);

    if (!audioEngine.isCuePlaying(cue.id))
    {
        juce::Logger::writeToLog(
            utf8Text("MainComponent::fadeOutSelectedCue: 選択中のキューは再生されていません。cueId=")
            + cue.id
            + ", cueName=" + cue.name);
        return;
    }

    const auto fadeSeconds = toolbarFadeOutSlider.getValue();
    audioEngine.fadeOutPlayingCue(cue.id, fadeSeconds);

    NetworkSyncManager::SyncEvent ev;
    ev.action = "fade_out_cue";
    ev.cueId = cue.id;
    ev.cueNumber = cue.cueNumber;
    ev.cueName = cue.name;
    ev.fadeSeconds = fadeSeconds;
    broadcastHostSyncEvent(ev);

    if (!audioEngine.isCuePlaying(cue.id))
        refreshNowPlayingLabel();
}

void MainComponent::applyFadeTimesToAllCues()
{
    auto fadeInSeconds = toolbarFadeInSlider.getValue();
    auto fadeOutSeconds = toolbarFadeOutSlider.getValue();

    if (cueList.getNumCues() <= 0)
    {
        juce::Logger::writeToLog(
            utf8Text("MainComponent::applyFadeTimesToAllCues: 適用するキューがありません。fadeInSeconds=")
            + juce::String(fadeInSeconds, 3)
            + ", fadeOutSeconds=" + juce::String(fadeOutSeconds, 3));
        return;
    }

    for (int index = 0; index < cueList.getNumCues(); ++index)
    {
        auto& cue = cueList.getCue(index);
        cue.fadeInSeconds = fadeInSeconds;
        cue.fadeOutSeconds = fadeOutSeconds;
        audioEngine.updatePlayingCueFadeDurations(cue.id, fadeInSeconds, fadeOutSeconds);
    }

    cueList.sendChangeMessage();
    juce::Logger::writeToLog(
        utf8Text("MainComponent::applyFadeTimesToAllCues: 全キューのフェード秒を更新しました。numCues=")
        + juce::String(cueList.getNumCues())
        + ", fadeInSeconds=" + juce::String(fadeInSeconds, 3)
        + ", fadeOutSeconds=" + juce::String(fadeOutSeconds, 3));
}

void MainComponent::stopAllCues()
{
    if (interruptSession.active)
    {
        interruptSession.resumeWhenFinished = false;
        interruptSession.snapshots.clear();
    }

    audioEngine.stopAll(true);
    refreshInterruptStatus();

    NetworkSyncManager::SyncEvent ev;
    ev.action = "stop_all";
    broadcastHostSyncEvent(ev);
    publishNetworkSnapshot();
}

bool MainComponent::tryBuildInterruptCue(Cue& interruptCue, juce::String& failureMessage) const
{
    switch (cueList.getInterruptSourceKind())
    {
        case CueList::InterruptSourceKind::none:
            failureMessage = utf8Text("割り込み曲が未設定です。「割り込み設定」から、キューまたはファイルを指定してください。");
            return false;

        case CueList::InterruptSourceKind::cue:
        {
            auto* sourceCue = cueList.findCueById(cueList.getInterruptCueId());
            if (sourceCue == nullptr)
            {
                failureMessage = utf8Text("割り込みに指定したキューが見つかりません。cueId=") + cueList.getInterruptCueId();
                return false;
            }

            interruptCue = *sourceCue;
            return true;
        }

        case CueList::InterruptSourceKind::file:
        {
            auto file = cueList.getInterruptFile();
            if (!file.existsAsFile())
            {
                failureMessage = utf8Text("割り込みファイルが見つかりません。filePath=") + file.getFullPathName();
                return false;
            }

            interruptCue = Cue();
            interruptCue.id = "forced-interrupt-file";
            interruptCue.name = file.getFileNameWithoutExtension();
            interruptCue.audioFile = file;
            interruptCue.autoAdvanceEnabled = false;
            interruptCue.fadeInSeconds = 0.0;
            interruptCue.fadeOutSeconds = 0.5;
            interruptCue.loopEnabled = false;
            return true;
        }
    }

    failureMessage = utf8Text("MainComponent::tryBuildInterruptCue: 不明な割り込み種別です。");
    return false;
}

juce::Array<AudioEngine::PlaybackSnapshot> MainComponent::captureSnapshotsForResume(const juce::String& interruptCueId) const
{
    auto snapshots = audioEngine.capturePlaybackSnapshots();

    for (int index = snapshots.size(); --index >= 0;)
        if (snapshots.getReference(index).cueId == interruptCueId)
            snapshots.remove(index);

    return snapshots;
}

void MainComponent::resumeSavedPlayback(const juce::Array<AudioEngine::PlaybackSnapshot>& snapshots)
{
    for (auto& snapshot : snapshots)
    {
        auto* cue = cueList.findCueById(snapshot.cueId);
        if (cue == nullptr)
        {
            juce::Logger::writeToLog(
                utf8Text("MainComponent::resumeSavedPlayback: 再開対象のキューが見つかりません。cueId=")
                + snapshot.cueId);
            continue;
        }

        if (snapshot.isWait)
        {
            if (snapshot.remainingWaitSeconds <= 0.05)
                continue;

            Cue waitCue = *cue;
            waitCue.waitSeconds = snapshot.remainingWaitSeconds;
            startCuePlayback(waitCue, 0.0, false, false);
            continue;
        }

        startCuePlayback(*cue, snapshot.positionSeconds, false, false);
    }
}

void MainComponent::playForcedInterrupt()
{
    Cue interruptCue;
    juce::String failureMessage;

    if (!tryBuildInterruptCue(interruptCue, failureMessage))
    {
        juce::Logger::writeToLog(utf8Text("MainComponent::playForcedInterrupt: ") + failureMessage);
        if (isHandlingRemoteCommand)
        {
            networkSyncManager.sendErrorToClient(activeRemoteCommandClientId, failureMessage);
            return;
        }
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            utf8Text("強制割り込み"),
            failureMessage);
        return;
    }

    if (interruptCue.audioFile != juce::File())
    {
        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(interruptCue.audioFile));
        if (reader == nullptr)
        {
            auto message = utf8Text("割り込み曲を読み込めませんでした。再生中のキューは止めていません。\nファイル: ")
                + interruptCue.audioFile.getFullPathName();
            juce::Logger::writeToLog(
                utf8Text("MainComponent::playForcedInterrupt: ファイルを読み込めません。cueId=")
                + interruptCue.id
                + ", cueName=" + interruptCue.name
                + ", filePath=" + interruptCue.audioFile.getFullPathName());
            if (isHandlingRemoteCommand)
            {
                networkSyncManager.sendErrorToClient(activeRemoteCommandClientId, message);
                return;
            }
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::WarningIcon,
                utf8Text("強制割り込み"),
                message);
            return;
        }
    }

    if (!interruptSession.active)
        interruptSession.snapshots = captureSnapshotsForResume(interruptCue.id);

    interruptSession.active = true;
    interruptSession.playbackCueId = interruptCue.id;
    interruptSession.resumeWhenFinished = true;

    audioEngine.stopAll(true);

    bool startedInterrupt = false;
    {
        const juce::ScopedValueSetter<bool> suppressGuard(suppressSyncBroadcast, true);
        startedInterrupt = startCuePlayback(interruptCue, 0.0, !isHandlingRemoteCommand, false);
    }

    if (!startedInterrupt)
    {
        auto snapshots = interruptSession.snapshots;
        interruptSession = {};
        resumeSavedPlayback(snapshots);
        refreshInterruptStatus();
        return;
    }

    NetworkSyncManager::SyncEvent ev;
    ev.action = "interrupt";
    broadcastHostSyncEvent(ev);
    refreshInterruptStatus();
    publishNetworkSnapshot();
}

void MainComponent::showInterruptSettings()
{
    InterruptSettingsDialog::show(cueList);
}

void MainComponent::refreshFadeButtonTexts()
{
    fadeInButton.setButtonText(utf8Text("フェードイン ") + juce::String(toolbarFadeInSlider.getValue(), 1) + "s");
    fadeOutButton.setButtonText(utf8Text("フェードアウト ") + juce::String(toolbarFadeOutSlider.getValue(), 1) + "s");
    publishNetworkSnapshot();
}

void MainComponent::showAppSettings()
{
    if (settingsWindow == nullptr)
    {
        settingsWindow = AppSettingsDialog::create(
            outputPairLabel,
            outputPairCombo,
            audioSettingsButton,
            settingsAutoVolumeToggle,
            autoVolumeTargetLabel,
            autoVolumeTargetSlider,
            toolbarFadeInLabel,
            toolbarFadeInSlider,
            toolbarFadeOutLabel,
            toolbarFadeOutSlider,
            applyFadeButton,
            interruptSettingsButton,
            keyMappingsButton,
            settingsNetworkSyncButton);
        settingsWindow->centreAroundComponent(this, settingsWindow->getWidth(), settingsWindow->getHeight());
    }

    settingsWindow->setVisible(true);
    settingsWindow->toFront(true);
}

void MainComponent::refreshInterruptStatus()
{
    juce::String configuredText;

    switch (cueList.getInterruptSourceKind())
    {
        case CueList::InterruptSourceKind::none:
            configuredText = utf8Text("割り込み: 未設定");
            break;

        case CueList::InterruptSourceKind::cue:
        {
            auto* cue = cueList.findCueById(cueList.getInterruptCueId());
            configuredText = cue != nullptr
                ? utf8Text("割り込み: ") + cue->cueNumber + " " + cue->name
                : utf8Text("割り込み: 指定キューが見つかりません");
            break;
        }

        case CueList::InterruptSourceKind::file:
            configuredText = utf8Text("割り込み: ") + cueList.getInterruptFile().getFileName();
            break;
    }

    if (interruptSession.active)
        configuredText = utf8Text("割り込み再生中    ") + configuredText;

    interruptStatusLabel.setText(configuredText, juce::dontSendNotification);
}

void MainComponent::prunePlayedCueIds()
{
    for (int index = playedCueIdsThisCycle.size(); --index >= 0;)
    {
        if (cueList.findCueById(playedCueIdsThisCycle[index]) == nullptr)
            playedCueIdsThisCycle.remove(index);
    }

    if (lastRandomCueId.isNotEmpty() && cueList.findCueById(lastRandomCueId) == nullptr)
        lastRandomCueId.clear();

    juce::String currentHistoryId;

    if (juce::isPositiveAndBelow(randomHistoryPosition, randomPlaybackHistory.size()))
        currentHistoryId = randomPlaybackHistory[randomHistoryPosition];

    for (int index = randomPlaybackHistory.size(); --index >= 0;)
        if (cueList.findCueById(randomPlaybackHistory[index]) == nullptr)
            randomPlaybackHistory.remove(index);

    randomHistoryPosition = currentHistoryId.isEmpty()
        ? -1
        : randomPlaybackHistory.indexOf(currentHistoryId);
}

void MainComponent::playAdjacentSong(int offset)
{
    if (cueList.isRandomPlaybackEnabled())
    {
        playAdjacentRandomSong(offset);
        return;
    }

    auto targetIndex = getAdjacentSongIndex(offset);

    if (!juce::isPositiveAndBelow(targetIndex, cueList.getNumCues()))
    {
        juce::Logger::writeToLog(
            utf8Text("MainComponent::playAdjacentSong: 移動先のキューがありません。")
            + " offset=" + juce::String(offset)
            + ", targetIndex=" + juce::String(targetIndex)
            + ", numCues=" + juce::String(cueList.getNumCues()));
        return;
    }

    stopForTrackChange();
    playCueAtIndex(targetIndex);
}

void MainComponent::playAdjacentRandomSong(int offset)
{
    if (offset < 0)
    {
        if (randomHistoryPosition <= 0)
        {
            juce::Logger::writeToLog(
                utf8Text("MainComponent::playAdjacentRandomSong: 戻れる曲がありません。historyPosition=")
                + juce::String(randomHistoryPosition)
                + ", historySize=" + juce::String(randomPlaybackHistory.size()));
            return;
        }

        auto cueId = randomPlaybackHistory[randomHistoryPosition - 1];
        auto targetIndex = findCueIndexById(cueId);

        if (targetIndex < 0)
        {
            juce::Logger::writeToLog(
                utf8Text("MainComponent::playAdjacentRandomSong: 履歴のキューが見つかりません。cueId=")
                + cueId);
            return;
        }

        auto savedPosition = randomHistoryPosition;
        --randomHistoryPosition;
        stopForTrackChange();

        suppressRandomHistory = true;
        auto played = playCueAtIndex(targetIndex);
        suppressRandomHistory = false;

        if (!played)
            randomHistoryPosition = savedPosition;

        refreshNowPlayingLabel();
        return;
    }

    if (randomHistoryPosition >= 0 && randomHistoryPosition + 1 < randomPlaybackHistory.size())
    {
        auto cueId = randomPlaybackHistory[randomHistoryPosition + 1];
        auto targetIndex = findCueIndexById(cueId);

        if (targetIndex < 0)
        {
            juce::Logger::writeToLog(
                utf8Text("MainComponent::playAdjacentRandomSong: 履歴の次のキューが見つかりません。cueId=")
                + cueId);
            return;
        }

        auto savedPosition = randomHistoryPosition;
        ++randomHistoryPosition;
        stopForTrackChange();

        suppressRandomHistory = true;
        auto played = playCueAtIndex(targetIndex);
        suppressRandomHistory = false;

        if (!played)
            randomHistoryPosition = savedPosition;

        refreshNowPlayingLabel();
        return;
    }

    stopForTrackChange();

    if (!playRandomCue(true))
    {
        juce::Logger::writeToLog(
            utf8Text("MainComponent::playAdjacentRandomSong: 次のランダム曲を再生できません。numCues=")
            + juce::String(cueList.getNumCues())
            + ", playedCount=" + juce::String(playedCueIdsThisCycle.size()));
    }
}

void MainComponent::stopForTrackChange()
{
    if (interruptSession.active)
    {
        interruptSession.resumeWhenFinished = false;
        interruptSession.snapshots.clear();
    }

    audioEngine.stopAll(true);

    NetworkSyncManager::SyncEvent ev;
    ev.action = "stop_all";
    broadcastHostSyncEvent(ev);
}

int MainComponent::findCueIndexById(const juce::String& cueId) const
{
    for (int index = 0; index < cueList.getNumCues(); ++index)
        if (cueList.getCue(index).id == cueId)
            return index;

    return -1;
}

int MainComponent::findPlaybackAnchorIndex() const
{
    if (latestStartedCueId.isNotEmpty())
    {
        for (int index = 0; index < cueList.getNumCues(); ++index)
        {
            if (cueList.getCue(index).id == latestStartedCueId
                && audioEngine.isCuePlaying(latestStartedCueId))
                return index;
        }
    }

    for (int index = cueList.getNumCues(); --index >= 0;)
        if (audioEngine.isCuePlaying(cueList.getCue(index).id))
            return index;

    return -1;
}

int MainComponent::getAdjacentSongIndex(int offset) const
{
    auto anchorIndex = findPlaybackAnchorIndex();

    if (!juce::isPositiveAndBelow(anchorIndex, cueList.getNumCues()))
        anchorIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(anchorIndex, cueList.getNumCues()))
        return offset > 0 && cueList.getNumCues() > 0 ? 0 : -1;

    auto targetIndex = anchorIndex + offset;
    if (!juce::isPositiveAndBelow(targetIndex, cueList.getNumCues()))
        return -1;

    return targetIndex;
}

bool MainComponent::canPlayAdjacentSong(int offset) const
{
    if (cueList.getNumCues() <= 0)
        return false;

    if (cueList.isRandomPlaybackEnabled())
    {
        if (offset < 0)
            return randomHistoryPosition > 0;

        if (randomHistoryPosition >= 0 && randomHistoryPosition + 1 < randomPlaybackHistory.size())
            return true;

        return true;
    }

    return getAdjacentSongIndex(offset) >= 0;
}

void MainComponent::recordRandomHistory(const juce::String& cueId)
{
    if (suppressRandomHistory || !cueList.isRandomPlaybackEnabled() || cueId.isEmpty())
        return;

    if (findCueIndexById(cueId) < 0)
        return;

    while (randomPlaybackHistory.size() > randomHistoryPosition + 1)
        randomPlaybackHistory.remove(randomPlaybackHistory.size() - 1);

    if (randomHistoryPosition >= 0
        && randomHistoryPosition < randomPlaybackHistory.size()
        && randomPlaybackHistory[randomHistoryPosition] == cueId)
        return;

    randomPlaybackHistory.add(cueId);
    randomHistoryPosition = randomPlaybackHistory.size() - 1;
}

void MainComponent::refreshNowPlayingLabel()
{
    juce::StringArray playingDescriptions;

    for (int index = 0; index < cueList.getNumCues(); ++index)
    {
        const auto& cue = cueList.getCue(index);
        if (audioEngine.isCuePlaying(cue.id))
            playingDescriptions.add(describePlayingCue(cue));
    }

    if (interruptSession.active
        && interruptSession.playbackCueId == "forced-interrupt-file"
        && audioEngine.isCuePlaying(interruptSession.playbackCueId))
    {
        playingDescriptions.add(utf8Text("割り込み ") + cueList.getInterruptFile().getFileName());
    }

    auto text = playingDescriptions.isEmpty()
        ? utf8Text("再生中: なし")
        : utf8Text("再生中: ") + playingDescriptions.joinIntoString(utf8Text("    |    "));

    nowPlayingLabel.setText(text, juce::dontSendNotification);
    previousSongButton.setEnabled(canPlayAdjacentSong(-1));
    nextSongButton.setEnabled(canPlayAdjacentSong(1));
    refreshPlaybackTime();
    publishNetworkSnapshot();
    repaint();
}

void MainComponent::timerCallback()
{
    refreshPlaybackTime();
    publishNetworkPlaybackTick();
}

juce::String MainComponent::formatPlaybackClock(double positionSeconds, double lengthSeconds) const
{
    auto elapsedSeconds = juce::jmax(0.0, positionSeconds);

    if (lengthSeconds > 0.0)
        elapsedSeconds = juce::jmin(elapsedSeconds, lengthSeconds);

    auto text = CueListComponent::formatDuration(elapsedSeconds);

    if (lengthSeconds > 0.0)
        text += " / " + CueListComponent::formatDuration(lengthSeconds);

    return text;
}

void MainComponent::refreshPlaybackTime()
{
    auto progressList = audioEngine.getPlaybackProgress();
    juce::StringArray clockTexts;

    auto appendProgress = [this, &clockTexts](const AudioEngine::PlaybackProgress& progress, bool includeLabel)
    {
        auto clockText = formatPlaybackClock(progress.positionSeconds, progress.lengthSeconds);

        if (!includeLabel)
        {
            clockTexts.add(clockText);
            return;
        }

        if (progress.cueId == "forced-interrupt-file")
        {
            clockTexts.add(utf8Text("割り込み ") + clockText);
            return;
        }

        if (auto* cue = cueList.findCueById(progress.cueId))
            clockTexts.add(cue->cueNumber + "  " + clockText);
        else
            clockTexts.add(clockText);
    };

    auto appendByCueId = [&progressList, &appendProgress](const juce::String& cueId, bool includeLabel)
    {
        for (int index = 0; index < progressList.size(); ++index)
        {
            if (progressList.getReference(index).cueId != cueId)
                continue;

            appendProgress(progressList.getReference(index), includeLabel);
            progressList.remove(index);
            return;
        }
    };

    if (latestStartedCueId.isNotEmpty())
        appendByCueId(latestStartedCueId, progressList.size() > 1);

    auto includeLabel = progressList.size() + clockTexts.size() > 1;

    for (auto& progress : progressList)
        appendProgress(progress, includeLabel);

    auto nextText = clockTexts.joinIntoString(utf8Text("    |    "));

    if (nextText == playbackTimeText)
        return;

    playbackTimeText = nextText;
    repaint(nowPlayingLabel.getBounds());
}

void MainComponent::refreshOutputPairSelector()
{
    updatingOutputPairSelector = true;
    outputPairCombo.clear(juce::dontSendNotification);

    auto pairCount = audioEngine.getOutputChannelPairCount();

    if (pairCount <= 0)
    {
        outputPairCombo.addItem(utf8Text("出力なし"), 1);
        outputPairCombo.setSelectedId(1, juce::dontSendNotification);
        outputPairCombo.setEnabled(false);
        updatingOutputPairSelector = false;
        return;
    }

    for (int pairIndex = 0; pairIndex < pairCount; ++pairIndex)
        outputPairCombo.addItem(audioEngine.getOutputChannelPairName(pairIndex), pairIndex + 1);

    auto activePair = juce::jlimit(0, pairCount - 1, audioEngine.getActiveOutputChannelPair());
    outputPairCombo.setSelectedId(activePair + 1, juce::dontSendNotification);
    outputPairCombo.setEnabled(true);
    updatingOutputPairSelector = false;
}

void MainComponent::updateWindowTitle()
{
    auto title = juce::String("CueStage");

    if (currentProjectFile != juce::File())
        title += " - " + currentProjectFile.getFileName();

    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setName(title);
}

juce::String MainComponent::describePlayingCue(const Cue& cue) const
{
    auto text = cue.cueNumber + "  " + cue.name;

    if (cue.audioFile != juce::File())
        text += "    " + cue.audioFile.getFileName();
    else
        text += utf8Text("    (待機)");

    return text;
}

void MainComponent::handleCueFinished(const juce::String& cueId, bool stoppedManually)
{
    struct RefreshWhenDone
    {
        MainComponent& owner;
        ~RefreshWhenDone() { owner.refreshNowPlayingLabel(); }
    };

    RefreshWhenDone refreshWhenDone { *this };

    if (interruptSession.active && cueId == interruptSession.playbackCueId)
    {
        if (audioEngine.isCuePlaying(cueId))
            return;

        auto snapshots = interruptSession.snapshots;
        auto shouldResume = interruptSession.resumeWhenFinished;
        interruptSession = {};
        refreshInterruptStatus();

        if (shouldResume)
        {
            audioEngine.stopAll(false);
            resumeSavedPlayback(snapshots);
        }

        return;
    }

    if (stoppedManually || interruptSession.active)
        return;

    // 親 PC と接続中のフォロワー PC では、自動継続も親 PC からの同期イベントで一括制御する
    if (networkSyncManager.getMode() == NetworkSyncManager::Mode::follower
        && networkSyncManager.isFollowerConnected())
        return;

    int finishedIndex = -1;

    for (int index = 0; index < cueList.getNumCues(); ++index)
    {
        if (cueList.getCue(index).id == cueId)
        {
            finishedIndex = index;
            break;
        }
    }

    if (finishedIndex < 0)
        return;

    const auto& finishedCue = cueList.getCue(finishedIndex);

    if (!finishedCue.autoAdvanceEnabled)
        return;

    if (cueList.isRandomPlaybackEnabled())
    {
        playedCueIdsThisCycle.addIfNotAlreadyThere(cueId);
        lastRandomCueId = cueId;
        playRandomCue(false);
        return;
    }

    auto nextIndex = finishedIndex + 1;

    if (nextIndex >= cueList.getNumCues())
        return;

    startCuePlayback(cueList.getCue(nextIndex), 0.0, true, false);
}

void MainComponent::selectAdjacentCue(int offset)
{
    auto selectedIndex = cueList.getSelectedIndex();
    auto newIndex = selectedIndex + offset;

    if (juce::isPositiveAndBelow(newIndex, cueList.getNumCues()))
    {
        cueList.setSelectedIndex(newIndex);
        cueList.sendChangeMessage();
    }
}

//==============================================================================
// プロジェクトの保存・読み込み

void MainComponent::saveProject()
{
    if (currentProjectFile == juce::File())
    {
        saveProjectAs();
        return;
    }

    auto parentDirectory = currentProjectFile.getParentDirectory();

    if (!parentDirectory.createDirectory())
    {
        juce::Logger::writeToLog(
            utf8Text("MainComponent::saveProject: 保存先フォルダを作成できません。directory=")
            + parentDirectory.getFullPathName());
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            utf8Text("保存エラー"),
            utf8Text("保存先フォルダを作成できません。\ndirectory=") + parentDirectory.getFullPathName());
        return;
    }

    if (!ProjectFile::saveToFile(cueList, currentProjectFile))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            utf8Text("保存エラー"),
            utf8Text("プロジェクトファイルの保存に失敗しました。\nfilePath=") + currentProjectFile.getFullPathName());
        return;
    }

    juce::Logger::writeToLog(
        utf8Text("MainComponent::saveProject: 保存しました。filePath=")
        + currentProjectFile.getFullPathName()
        + ", numCues=" + juce::String(cueList.getNumCues()));
    updateWindowTitle();
    saveButton.setButtonText(utf8Text("保存済"));

    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::Timer::callAfterDelay(1200, [safeThis]
    {
        if (safeThis != nullptr)
            safeThis->saveButton.setButtonText(utf8Text("保存"));
    });
}

void MainComponent::saveProjectAs()
{
    auto suggestedFile = currentProjectFile != juce::File()
        ? currentProjectFile
        : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
              .getChildFile(utf8Text("新規プロジェクト.cuestage"));

    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("プロジェクトを保存"),
        suggestedFile,
        "*.cuestage");

    auto chooserFlags = juce::FileBrowserComponent::saveMode
        | juce::FileBrowserComponent::canSelectFiles
        | juce::FileBrowserComponent::warnAboutOverwriting;

    activeFileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser)
    {
        auto file = chooser.getResult();

        if (file == juce::File())
            return;

        if (!file.hasFileExtension("cuestage"))
            file = file.withFileExtension("cuestage");

        currentProjectFile = file;
        saveProject();
    });
}

void MainComponent::openProject()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("プロジェクトを開く"),
        juce::File(),
        "*.cuestage");

    activeFileChooser->launchAsync(juce::FileBrowserComponent::openMode, [this](const juce::FileChooser& chooser)
    {
        auto file = chooser.getResult();

        if (file == juce::File())
            return;

        if (ProjectFile::loadFromFile(cueList, file))
        {
            currentProjectFile = file;
            updateWindowTitle();
        }
        else
        {
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::WarningIcon,
                utf8Text("読み込みエラー"),
                utf8Text("プロジェクトファイルの読み込みに失敗しました。\nfilePath=") + file.getFullPathName());
        }
    });
}


//==============================================================================
// リモート操作 / 複数 PC ネットワーク同期

void MainComponent::showNetworkSyncDialog()
{
    if (networkSyncWindow == nullptr)
    {
        networkSyncWindow = std::make_unique<NetworkSyncDialog>(networkSyncManager);
        networkSyncWindow->centreAroundComponent(this, networkSyncWindow->getWidth(), networkSyncWindow->getHeight());
    }

    networkSyncWindow->refreshStatus();
    networkSyncWindow->setVisible(true);
    networkSyncWindow->toFront(true);
}

void MainComponent::refreshNetworkSyncButton()
{
    auto status = networkSyncManager.getStatusSnapshot();
    networkSyncButton.setButtonText(status.summaryText);

    if (status.mode == NetworkSyncManager::Mode::host && status.running)
        networkSyncButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1b5e37));
    else if (status.mode == NetworkSyncManager::Mode::follower && status.followerConnected)
        networkSyncButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1d4e89));
    else if (status.mode != NetworkSyncManager::Mode::off)
        networkSyncButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff6b4b12));
    else
        networkSyncButton.removeColour(juce::TextButton::buttonColourId);
}

void MainComponent::handleNetworkSyncStatusChanged()
{
    refreshNetworkSyncButton();
    if (networkSyncWindow != nullptr)
        networkSyncWindow->refreshStatus();

    publishNetworkSnapshot();
}

juce::var MainComponent::buildNetworkStateSnapshot() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("type", "snapshot");

    juce::Array<juce::var> cuesArray;
    for (int index = 0; index < cueList.getNumCues(); ++index)
    {
        const auto& cue = cueList.getCue(index);
        auto* cueObj = new juce::DynamicObject();
        cueObj->setProperty("id", cue.id);
        cueObj->setProperty("cueNumber", cue.cueNumber);
        cueObj->setProperty("name", cue.name);
        cueObj->setProperty("colorHex", "#" + cue.colorLabel.toDisplayString(false));
        cueObj->setProperty("durationText", cueListComponent.getCueDurationText(index));
        cueObj->setProperty("autoAdvance", cue.autoAdvanceEnabled);
        cueObj->setProperty("loop", cue.loopEnabled);
        cueObj->setProperty("isWait", cue.audioFile == juce::File());
        cuesArray.add(juce::var(cueObj));
    }
    root->setProperty("cues", cuesArray);

    juce::String selectedCueId;
    auto selectedIndex = cueList.getSelectedIndex();
    if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        selectedCueId = cueList.getCue(selectedIndex).id;
    root->setProperty("selectedCueId", selectedCueId);

    juce::Array<juce::var> playingArray;
    for (const auto& progress : audioEngine.getPlaybackProgress())
    {
        auto* pObj = new juce::DynamicObject();
        pObj->setProperty("cueId", progress.cueId);
        pObj->setProperty("positionSeconds", progress.positionSeconds);
        pObj->setProperty("lengthSeconds", progress.lengthSeconds);
        pObj->setProperty("isWait", progress.isWait);
        playingArray.add(juce::var(pObj));
    }
    root->setProperty("playing", playingArray);

    root->setProperty("nowPlayingText", nowPlayingLabel.getText());
    root->setProperty("playbackTimeText", playbackTimeText);
    root->setProperty("canPlayPrev", canPlayAdjacentSong(-1));
    root->setProperty("canPlayNext", canPlayAdjacentSong(1));
    root->setProperty("randomEnabled", cueList.isRandomPlaybackEnabled());
    root->setProperty("autoVolumeEnabled", audioEngine.isAutoVolumeEnabled());
    root->setProperty("masterVolumePercent", audioEngine.getMasterVolumePercent());
    root->setProperty("masterMuted", audioEngine.isMasterMuted());
    root->setProperty("fadeInSeconds", toolbarFadeInSlider.getValue());
    root->setProperty("fadeOutSeconds", toolbarFadeOutSlider.getValue());
    root->setProperty("connectedClients", networkSyncManager.getTotalConnectedClients());

    auto* interruptObj = new juce::DynamicObject();
    interruptObj->setProperty("active", interruptSession.active);
    interruptObj->setProperty("statusText", interruptStatusLabel.getText());
    root->setProperty("interrupt", juce::var(interruptObj));

    return juce::var(root);
}

juce::var MainComponent::buildNetworkPlaybackTick() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("type", "playback_tick");
    root->setProperty("playbackTimeText", playbackTimeText);

    juce::Array<juce::var> playingArray;
    for (const auto& progress : audioEngine.getPlaybackProgress())
    {
        auto* pObj = new juce::DynamicObject();
        pObj->setProperty("cueId", progress.cueId);
        pObj->setProperty("positionSeconds", progress.positionSeconds);
        pObj->setProperty("lengthSeconds", progress.lengthSeconds);
        playingArray.add(juce::var(pObj));
    }
    root->setProperty("playing", playingArray);
    return juce::var(root);
}

void MainComponent::publishNetworkSnapshot()
{
    networkSyncManager.publishStateSnapshot(buildNetworkStateSnapshot());
}

void MainComponent::publishNetworkPlaybackTick()
{
    if (!networkSyncManager.isHostRunning() || networkSyncManager.getTotalConnectedClients() <= 0)
        return;

    if (playbackTimeText.isEmpty())
        return;

    networkSyncManager.publishPlaybackTick(buildNetworkPlaybackTick());
}

void MainComponent::handleRemoteCommand(const NetworkSyncManager::RemoteCommand& command)
{
    const juce::ScopedValueSetter<bool> handlingGuard(isHandlingRemoteCommand, true);
    const juce::ScopedValueSetter<juce::String> clientGuard(activeRemoteCommandClientId, command.clientId);

    if (command.action == "go")
    {
        goCue();
    }
    else if (command.action == "play")
    {
        playSelectedCue();
    }
    else if (command.action == "play_cue")
    {
        auto index = findCueIndexById(command.cueId);
        if (index >= 0)
            playCueAtIndex(index);
        else
            networkSyncManager.sendErrorToClient(command.clientId, utf8Text("指定されたキューが見つかりません。"));
    }
    else if (command.action == "stop")
    {
        stopSelectedCue();
    }
    else if (command.action == "stop_all")
    {
        stopAllCues();
    }
    else if (command.action == "fade_in")
    {
        fadeInSelectedCue();
    }
    else if (command.action == "fade_out")
    {
        fadeOutSelectedCue();
    }
    else if (command.action == "prev_song")
    {
        playAdjacentSong(-1);
    }
    else if (command.action == "next_song")
    {
        playAdjacentSong(1);
    }
    else if (command.action == "interrupt")
    {
        playForcedInterrupt();
    }
    else if (command.action == "select_cue")
    {
        auto index = findCueIndexById(command.cueId);
        if (juce::isPositiveAndBelow(index, cueList.getNumCues()))
        {
            cueList.setSelectedIndex(index);
            cueList.sendChangeMessage();

            NetworkSyncManager::SyncEvent ev;
            ev.action = "select_cue";
            ev.cueId = cueList.getCue(index).id;
            ev.cueNumber = cueList.getCue(index).cueNumber;
            ev.cueName = cueList.getCue(index).name;
            broadcastHostSyncEvent(ev);
        }
    }
    else if (command.action == "set_random")
    {
        applyRandomPlaybackEnabled(command.boolValue);
    }
    else if (command.action == "set_auto_volume")
    {
        applyAutoVolumeEnabled(command.boolValue);
    }
    else if (command.action == "set_master_volume")
    {
        masterVolumeSlider.setValue(juce::jlimit(0.0, 100.0, command.doubleValue), juce::dontSendNotification);
        handleMasterVolumeSliderChanged();
    }
    else if (command.action == "set_master_mute")
    {
        masterMuteButton.setToggleState(command.boolValue, juce::dontSendNotification);
        toggleMasterMute();
    }
}

int MainComponent::findCueIndexForSyncEvent(const NetworkSyncManager::SyncEvent& event) const
{
    if (event.cueId.isNotEmpty())
    {
        auto exactIndex = findCueIndexById(event.cueId);
        if (exactIndex >= 0)
            return exactIndex;
    }

    if (event.cueNumber.isNotEmpty() && event.cueName.isNotEmpty())
    {
        for (int index = 0; index < cueList.getNumCues(); ++index)
        {
            const auto& cue = cueList.getCue(index);
            if (cue.cueNumber == event.cueNumber && cue.name == event.cueName)
                return index;
        }
    }

    if (event.cueName.isNotEmpty())
    {
        for (int index = 0; index < cueList.getNumCues(); ++index)
            if (cueList.getCue(index).name == event.cueName)
                return index;
    }

    return -1;
}

void MainComponent::handleFollowerSyncEvent(const NetworkSyncManager::SyncEvent& event)
{
    if (event.localDelayMs > 5)
    {
        juce::Component::SafePointer<MainComponent> safeThis(this);
        juce::Timer::callAfterDelay(static_cast<int>(event.localDelayMs), [safeThis, event]
        {
            if (safeThis != nullptr)
                safeThis->executeFollowerSyncEventNow(event);
        });
        return;
    }

    executeFollowerSyncEventNow(event);
}

void MainComponent::executeFollowerSyncEventNow(const NetworkSyncManager::SyncEvent& event)
{
    const juce::ScopedValueSetter<bool> suppressGuard(suppressSyncBroadcast, true);

    if (event.action == "play_cue")
    {
        auto index = findCueIndexForSyncEvent(event);
        if (juce::isPositiveAndBelow(index, cueList.getNumCues()))
            startCuePlayback(cueList.getCue(index), event.startPositionSeconds, false, true, event.fadeSeconds);
    }
    else if (event.action == "stop_cue")
    {
        auto index = findCueIndexForSyncEvent(event);
        if (juce::isPositiveAndBelow(index, cueList.getNumCues()))
            audioEngine.stopCue(cueList.getCue(index).id, true);
        else if (event.cueId.isNotEmpty())
            audioEngine.stopCue(event.cueId, true);
    }
    else if (event.action == "stop_all")
    {
        stopAllCues();
    }
    else if (event.action == "fade_in_cue")
    {
        auto index = findCueIndexForSyncEvent(event);
        if (juce::isPositiveAndBelow(index, cueList.getNumCues()))
            audioEngine.fadeInPlayingCue(cueList.getCue(index).id, event.fadeSeconds);
    }
    else if (event.action == "fade_out_cue")
    {
        auto index = findCueIndexForSyncEvent(event);
        if (juce::isPositiveAndBelow(index, cueList.getNumCues()))
        {
            const auto& cue = cueList.getCue(index);
            audioEngine.fadeOutPlayingCue(cue.id, event.fadeSeconds);
            if (!audioEngine.isCuePlaying(cue.id))
                refreshNowPlayingLabel();
        }
    }
    else if (event.action == "select_cue")
    {
        auto index = findCueIndexForSyncEvent(event);
        if (juce::isPositiveAndBelow(index, cueList.getNumCues()))
        {
            cueList.setSelectedIndex(index);
            cueList.sendChangeMessage();
        }
    }
    else if (event.action == "interrupt")
    {
        playForcedInterrupt();
    }
    else if (event.action == "set_random")
    {
        applyRandomPlaybackEnabled(event.boolValue);
    }
    else if (event.action == "set_auto_volume")
    {
        applyAutoVolumeEnabled(event.boolValue);
    }
    else if (event.action == "set_master_volume")
    {
        if (networkSyncManager.getSettings().followerSyncMasterVolume)
        {
            masterVolumeSlider.setValue(juce::jlimit(0.0, 100.0, event.doubleValue), juce::dontSendNotification);
            handleMasterVolumeSliderChanged();
        }
    }
    else if (event.action == "set_master_mute")
    {
        if (networkSyncManager.getSettings().followerSyncMasterVolume)
        {
            masterMuteButton.setToggleState(event.boolValue, juce::dontSendNotification);
            toggleMasterMute();
        }
    }
}

void MainComponent::broadcastHostSyncEvent(const NetworkSyncManager::SyncEvent& event)
{
    if (suppressSyncBroadcast)
        return;

    if (networkSyncManager.getMode() != NetworkSyncManager::Mode::host)
        return;

    networkSyncManager.broadcastSyncEvent(event);
}
