#include "MainComponent.h"
#include "AudioSettingsDialog.h"
#include "ProjectFile.h"
#include "Utf8Text.h"
#include "WindowsMediaFoundationAudioFormat.h"

MainComponent::MainComponent()
    : audioEngine(formatManager),
      cueListComponent(cueList, audioEngine),
      cueEditorPanel(cueList, formatManager)
{
    formatManager.registerBasicFormats();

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
    addAndMakeVisible(addCueButton);
    addAndMakeVisible(addEmptyCueButton);
    addAndMakeVisible(removeCueButton);
    addAndMakeVisible(openButton);
    addAndMakeVisible(saveButton);
    addAndMakeVisible(audioSettingsButton);
    addAndMakeVisible(keyMappingsButton);

    goButton.onClick = [this] { goCue(); };
    playButton.onClick = [this] { playSelectedCue(); };
    stopButton.onClick = [this] { stopSelectedCue(); };
    stopAllButton.onClick = [this] { stopAllCues(); };
    addCueButton.onClick = [this] { addCueFromFileChooser(); };
    addEmptyCueButton.onClick = [this] { addEmptyCue(); };
    removeCueButton.onClick = [this] { removeSelectedCue(); };
    openButton.onClick = [this] { openProject(); };
    saveButton.onClick = [this] { saveProject(); };
    audioSettingsButton.onClick = [this] { AudioSettingsDialog::show(audioEngine.getDeviceManager()); };
    keyMappingsButton.onClick = [this] { showKeyMappingsEditor(); };

    // ボタンをクリックしてもキーボードフォーカスを奪わないようにする
    // (クリック直後でもSpaceキー等のショートカットが常に効くようにするため)
    for (auto* button : { &goButton, &playButton, &stopButton, &stopAllButton,
                          &addCueButton, &addEmptyCueButton, &removeCueButton,
                          &openButton, &saveButton, &audioSettingsButton, &keyMappingsButton })
    {
        button->setMouseClickGrabsKeyboardFocus(false);
    }

    cueListComponent.onCuePlayRequested = [this](int index)
    {
        cueList.setSelectedIndex(index);
        goCue();
    };

    // キューの再生が自然に終わったら自動継続(オートフォロー)を判定する
    audioEngine.onCueFinished = [this](const juce::String& cueId)
    {
        handleCueFinished(cueId);
    };

    // キーボードショートカット(コマンド)の登録と、保存済みキー割り当ての読み込み
    commandManager.registerAllCommandsForTarget(this);
    commandManager.setFirstCommandTarget(this);
    loadKeyMappings();
    addKeyListener(commandManager.getKeyMappings());
    commandManager.getKeyMappings()->addChangeListener(this);

    setWantsKeyboardFocus(true);
    setSize(1080, 680);
}

MainComponent::~MainComponent()
{
    commandManager.getKeyMappings()->removeChangeListener(this);
    saveKeyMappings();
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff232323));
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
    toolbar.removeFromLeft(16);
    addCueButton.setBounds(toolbar.removeFromLeft(92));
    toolbar.removeFromLeft(4);
    addEmptyCueButton.setBounds(toolbar.removeFromLeft(100));
    toolbar.removeFromLeft(4);
    removeCueButton.setBounds(toolbar.removeFromLeft(92));
    toolbar.removeFromLeft(16);
    openButton.setBounds(toolbar.removeFromLeft(60));
    toolbar.removeFromLeft(4);
    saveButton.setBounds(toolbar.removeFromLeft(60));
    toolbar.removeFromLeft(16);
    audioSettingsButton.setBounds(toolbar.removeFromLeft(104));
    toolbar.removeFromLeft(4);
    keyMappingsButton.setBounds(toolbar.removeFromLeft(104));

    area.removeFromTop(8);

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
                        commandAddEmptyCue,
                        commandRemoveSelectedCue,
                        commandSelectPreviousCue,
                        commandSelectNextCue,
                        commandOpenProject,
                        commandSaveProject,
                        commandShowAudioSettings,
                        commandShowKeyMappings });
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
                           utf8Text("選択中のキューを再生します(選択は移動しません)"),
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
        case commandAddCueFromFile:    addCueFromFileChooser();  return true;
        case commandAddEmptyCue:       addEmptyCue();            return true;
        case commandRemoveSelectedCue: removeSelectedCue();      return true;
        case commandSelectPreviousCue: selectAdjacentCue(-1);    return true;
        case commandSelectNextCue:     selectAdjacentCue(1);     return true;
        case commandOpenProject:       openProject();            return true;
        case commandSaveProject:       saveProject();            return true;
        case commandShowAudioSettings: AudioSettingsDialog::show(audioEngine.getDeviceManager()); return true;
        case commandShowKeyMappings:   showKeyMappingsEditor();  return true;
        default:                       break;
    }

    return false;
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster* source)
{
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

//==============================================================================
// キュー操作・再生関連

void MainComponent::addCueFromFileChooser()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("オーディオファイルを選択"),
        juce::File(),
        "*.wav;*.aiff;*.aif;*.mp3;*.m4a;*.mp4;*.aac");

    auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems;

    activeFileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser)
    {
        auto selectedFiles = chooser.getResults();

        for (auto& file : selectedFiles)
        {
            Cue newCue;
            newCue.name = file.getFileNameWithoutExtension();
            newCue.cueNumber = juce::String(cueList.getNumCues() + 1);
            newCue.audioFile = file;
            cueList.addCue(newCue);
        }

        if (!selectedFiles.isEmpty())
            cueList.sendChangeMessage();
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

bool MainComponent::startCuePlayback(const Cue& cue)
{
    if (audioEngine.playCue(cue))
        return true;

    juce::AlertWindow::showMessageBoxAsync(
        juce::AlertWindow::WarningIcon,
        utf8Text("再生エラー"),
        utf8Text("キューの再生に失敗しました。オーディオファイルが存在し、対応形式か確認してください。\nキュー名: ") + cue.name
            + utf8Text("\nファイル: ") + cue.audioFile.getFullPathName());

    return false;
}

void MainComponent::goCue()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    if (!startCuePlayback(cueList.getCue(selectedIndex)))
        return;

    if (selectedIndex + 1 < cueList.getNumCues())
        cueList.setSelectedIndex(selectedIndex + 1);

    cueList.sendChangeMessage();
}

void MainComponent::playSelectedCue()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    startCuePlayback(cueList.getCue(selectedIndex));
}

void MainComponent::stopSelectedCue()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    audioEngine.stopCue(cueList.getCue(selectedIndex).id, true);
}

void MainComponent::stopAllCues()
{
    audioEngine.stopAll(true);
}

void MainComponent::handleCueFinished(const juce::String& cueId)
{
    // 終了したキューをリストから探す
    int finishedIndex = -1;

    for (int i = 0; i < cueList.getNumCues(); ++i)
    {
        if (cueList.getCue(i).id == cueId)
        {
            finishedIndex = i;
            break;
        }
    }

    if (finishedIndex < 0)
        return;

    const auto& finishedCue = cueList.getCue(finishedIndex);

    if (!finishedCue.autoAdvanceEnabled)
        return;

    auto nextIndex = finishedIndex + 1;

    if (nextIndex >= cueList.getNumCues())
        return;

    // 次のキューを自動再生する(選択位置は動かさない)。
    // 次のキューも自動継続がONなら、その終了時にさらに連鎖していく。
    startCuePlayback(cueList.getCue(nextIndex));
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

    if (!ProjectFile::saveToFile(cueList, currentProjectFile))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            utf8Text("保存エラー"),
            utf8Text("プロジェクトファイルの保存に失敗しました。\nfilePath=") + currentProjectFile.getFullPathName());
    }
}

void MainComponent::saveProjectAs()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("プロジェクトを保存"),
        juce::File(),
        "*.cuestage");

    auto chooserFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting;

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
