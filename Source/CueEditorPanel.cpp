#include "CueEditorPanel.h"
#include "AudioFileDrop.h"
#include "AudioMetadata.h"

CueEditorPanel::CueEditorPanel(CueList& cueListToEdit, AudioEngine& audioEngineToUse,
                               juce::AudioFormatManager& formatManagerToUse,
                               LoudnessCache& loudnessCacheToUse)
    : cueList(cueListToEdit),
      audioEngine(audioEngineToUse),
      formatManager(formatManagerToUse),
      loudnessCache(loudnessCacheToUse),
      waveformDisplay(formatManagerToUse)
{
    addAndMakeVisible(nameLabel);
    addAndMakeVisible(nameEditor);
    addAndMakeVisible(cueNumberLabel);
    addAndMakeVisible(cueNumberEditor);
    addAndMakeVisible(fileLabel);
    addAndMakeVisible(fileDisplay);
    addAndMakeVisible(browseFileButton);
    addAndMakeVisible(artistLabel);
    addAndMakeVisible(artistDisplay);
    addAndMakeVisible(gainLabel);
    addAndMakeVisible(gainSlider);
    addAndMakeVisible(autoGainLabel);
    addAndMakeVisible(autoGainDisplay);
    addAndMakeVisible(fadeInLabel);
    addAndMakeVisible(fadeInSlider);
    addAndMakeVisible(fadeOutLabel);
    addAndMakeVisible(fadeOutSlider);
    addAndMakeVisible(waitLabel);
    addAndMakeVisible(waitSlider);
    addAndMakeVisible(autoAdvanceToggle);
    addAndMakeVisible(loopToggle);
    addAndMakeVisible(colorButton);
    addAndMakeVisible(waveformDisplay);

    fileDisplay.setReadOnly(true);
    artistDisplay.setReadOnly(true);
    autoGainDisplay.setReadOnly(true);

    gainSlider.setRange(-60.0, 12.0, 0.1);
    gainSlider.setTextValueSuffix(" dB");
    gainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    gainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);

    fadeInSlider.setRange(0.0, 30.0, 0.1);
    fadeInSlider.setTextValueSuffix(" s");
    fadeInSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    fadeInSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);

    fadeOutSlider.setRange(0.0, 30.0, 0.1);
    fadeOutSlider.setTextValueSuffix(" s");
    fadeOutSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    fadeOutSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);

    // 待機時間は、ファイル未設定のキュー(待機キュー)をGoしたときに使われる
    waitSlider.setRange(0.0, 600.0, 0.1);
    waitSlider.setTextValueSuffix(" s");
    waitSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    waitSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);
    waitSlider.setSkewFactorFromMidPoint(10.0);

    nameEditor.onTextChange = [this] { applyChangesToSelectedCue(); };
    cueNumberEditor.onTextChange = [this] { applyChangesToSelectedCue(); };
    gainSlider.onValueChange = [this] { applyChangesToSelectedCue(); };
    fadeInSlider.onValueChange = [this] { applyChangesToSelectedCue(); };
    fadeOutSlider.onValueChange = [this] { applyChangesToSelectedCue(); };
    waitSlider.onValueChange = [this] { applyChangesToSelectedCue(); };
    autoAdvanceToggle.onClick = [this] { applyChangesToSelectedCue(); };
    loopToggle.onClick = [this] { applyChangesToSelectedCue(); };
    colorButton.onClick = [this] { showColorPicker(); };
    browseFileButton.onClick = [this] { browseForAudioFile(); };

    cueList.addChangeListener(this);
    refreshFromSelectedCue();
}

CueEditorPanel::~CueEditorPanel()
{
    cueList.removeChangeListener(this);
}

void CueEditorPanel::resized()
{
    auto area = getLocalBounds().reduced(8);

    auto row = area.removeFromTop(24);
    nameLabel.setBounds(row.removeFromLeft(120));
    nameEditor.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    cueNumberLabel.setBounds(row.removeFromLeft(120));
    cueNumberEditor.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    fileLabel.setBounds(row.removeFromLeft(120));
    browseFileButton.setBounds(row.removeFromRight(70));
    row.removeFromRight(4);
    fileDisplay.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    artistLabel.setBounds(row.removeFromLeft(120));
    artistDisplay.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    gainLabel.setBounds(row.removeFromLeft(120));
    gainSlider.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    autoGainLabel.setBounds(row.removeFromLeft(120));
    autoGainDisplay.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    fadeInLabel.setBounds(row.removeFromLeft(120));
    fadeInSlider.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    fadeOutLabel.setBounds(row.removeFromLeft(120));
    fadeOutSlider.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    waitLabel.setBounds(row.removeFromLeft(120));
    waitSlider.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(24);
    autoAdvanceToggle.setBounds(row);
    area.removeFromTop(4);

    row = area.removeFromTop(28);
    loopToggle.setBounds(row.removeFromLeft(140));
    colorButton.setBounds(row.removeFromLeft(140));
    area.removeFromTop(8);

    waveformDisplay.setBounds(area.removeFromTop(140));
}

void CueEditorPanel::paintOverChildren(juce::Graphics& g)
{
    if (!fileDragActive)
        return;

    auto bounds = getLocalBounds();
    g.setColour(juce::Colours::orange.withAlpha(0.16f));
    g.fillRect(bounds);
    g.setColour(juce::Colours::orange);
    g.drawRect(bounds, 2);

    auto hasSelection = juce::isPositiveAndBelow(cueList.getSelectedIndex(), cueList.getNumCues());
    auto message = hasSelection
        ? utf8Text("ドロップして選択中のキューに音源を設定")
        : utf8Text("ドロップしてキューを追加");

    auto textArea = bounds.withSizeKeepingCentre(juce::jmin(360, bounds.getWidth() - 16), 44);
    g.setColour(juce::Colour(0xee1a1a1a));
    g.fillRoundedRectangle(textArea.toFloat(), 6.0f);
    g.setColour(juce::Colours::white);
    g.setFont(15.0f);
    g.drawFittedText(message, textArea.reduced(8, 4), juce::Justification::centred, 2);
}

bool CueEditorPanel::isInterestedInFileDrag(const juce::StringArray& files)
{
    return AudioFileDrop::dragContainsAudio(files);
}

void CueEditorPanel::fileDragEnter(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(files, x, y);

    if (fileDragActive)
        return;

    fileDragActive = true;
    repaint();
}

void CueEditorPanel::fileDragExit(const juce::StringArray& files)
{
    juce::ignoreUnused(files);

    if (!fileDragActive)
        return;

    fileDragActive = false;
    repaint();
}

void CueEditorPanel::filesDropped(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(x, y);
    fileDragActive = false;
    repaint();

    auto audioFiles = AudioFileDrop::collectAudioFiles(files);
    if (audioFiles.isEmpty())
    {
        AudioFileDrop::notifyNoSupportedAudio("CueEditorPanel::filesDropped", files);
        return;
    }

    auto selectedIndex = cueList.getSelectedIndex();
    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        auto insertIndex = cueList.getNumCues();
        AudioFileDrop::insertAudioCues(cueList, audioFiles, insertIndex);
        cueList.setSelectedIndex(insertIndex);
        cueList.sendChangeMessage();
        return;
    }

    AudioFileDrop::assignAudioFile(cueList.getCue(selectedIndex), audioFiles.getReference(0));

    if (audioFiles.size() > 1)
    {
        juce::Array<juce::File> remainingFiles;
        for (int index = 1; index < audioFiles.size(); ++index)
            remainingFiles.add(audioFiles.getReference(index));

        AudioFileDrop::insertAudioCues(cueList, remainingFiles, selectedIndex + 1);
    }

    cueList.setSelectedIndex(selectedIndex);
    cueList.sendChangeMessage();
}

void CueEditorPanel::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &cueList)
    {
        refreshFromSelectedCue();
        return;
    }

    if (auto* colourSelector = dynamic_cast<juce::ColourSelector*>(source))
    {
        auto selectedIndex = cueList.getSelectedIndex();

        if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        {
            cueList.getCue(selectedIndex).colorLabel = colourSelector->getCurrentColour();
            colorButton.setColour(juce::TextButton::buttonColourId, colourSelector->getCurrentColour());
            cueList.sendChangeMessage();
        }
    }
}

void CueEditorPanel::refreshFromSelectedCue()
{
    isUpdatingFromModel = true;

    auto selectedIndex = cueList.getSelectedIndex();

    if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        setEnabled(true);

        const auto& cue = cueList.getCue(selectedIndex);

        if (!nameEditor.hasKeyboardFocus(true))
            nameEditor.setText(cue.name, juce::dontSendNotification);

        if (!cueNumberEditor.hasKeyboardFocus(true))
            cueNumberEditor.setText(cue.cueNumber, juce::dontSendNotification);

        fileDisplay.setText(cue.audioFile.getFullPathName(), juce::dontSendNotification);

        if (cue.audioFile != juce::File())
        {
            auto artistName = resolveArtistName(cue.audioFile);
            artistDisplay.setText(artistName, juce::dontSendNotification);
            artistDisplay.setTextToShowWhenEmpty(artistName.isEmpty() ? utf8Text("(なし)") : juce::String(),
                                                 juce::Colours::grey);
        }
        else
        {
            artistDisplay.setText({}, juce::dontSendNotification);
            artistDisplay.setTextToShowWhenEmpty({}, juce::Colours::grey);
        }

        gainSlider.setValue(cue.gainDecibels, juce::dontSendNotification);
        fadeInSlider.setValue(cue.fadeInSeconds, juce::dontSendNotification);
        fadeOutSlider.setValue(cue.fadeOutSeconds, juce::dontSendNotification);
        waitSlider.setValue(cue.waitSeconds, juce::dontSendNotification);
        autoAdvanceToggle.setToggleState(cue.autoAdvanceEnabled, juce::dontSendNotification);
        loopToggle.setToggleState(cue.loopEnabled, juce::dontSendNotification);
        colorButton.setColour(juce::TextButton::buttonColourId, cue.colorLabel);

        waveformDisplay.setAudioFile(cue.audioFile);
        refreshLoudnessInfo();
    }
    else
    {
        setEnabled(false);
        fileDisplay.setText({}, juce::dontSendNotification);
        artistDisplay.setText({}, juce::dontSendNotification);
        artistDisplay.setTextToShowWhenEmpty({}, juce::Colours::grey);
        autoGainDisplay.setText({}, juce::dontSendNotification);
        waveformDisplay.setAudioFile(juce::File());
    }

    isUpdatingFromModel = false;
}

void CueEditorPanel::refreshLoudnessInfo()
{
    auto selectedIndex = cueList.getSelectedIndex();
    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
    {
        autoGainDisplay.setText({}, juce::dontSendNotification);
        return;
    }

    const auto& cue = cueList.getCue(selectedIndex);
    if (cue.audioFile == juce::File())
    {
        autoGainDisplay.setText(utf8Text("(ファイル未設定)"), juce::dontSendNotification);
        return;
    }

    LoudnessMeasurement measurement;
    if (loudnessCache.getMeasurement(cue.audioFile, measurement))
    {
        if (!measurement.valid)
        {
            autoGainDisplay.setText(utf8Text("測定不可"), juce::dontSendNotification);
            return;
        }

        if (measurement.isSilent)
        {
            autoGainDisplay.setText(utf8Text("無音のため補正なし (0.0 dB)"), juce::dontSendNotification);
            return;
        }

        auto norm = LoudnessAnalyzer::calculateNormalizationGain(
            measurement, audioEngine.getAutoVolumeTargetLufs());
        auto sign = norm.gainDecibels >= 0.0 ? "+" : "";
        auto gainText = juce::String(sign) + juce::String(norm.gainDecibels, 1) + " dB";
        auto detailText = " (" + juce::String(measurement.integratedLufs, 1)
            + " LUFS / Peak " + juce::String(measurement.samplePeakDbfs, 1) + " dBFS)";

        if (audioEngine.isAutoVolumeEnabled())
        {
            auto summary = gainText + (norm.peakLimited ? utf8Text(" [ピーク制限]") : juce::String()) + detailText;
            autoGainDisplay.setText(summary, juce::dontSendNotification);
        }
        else
        {
            auto summary = utf8Text("OFF (候補 ") + gainText + ")" + detailText;
            autoGainDisplay.setText(summary, juce::dontSendNotification);
        }
        return;
    }

    if (loudnessCache.isFilePending(cue.audioFile))
        autoGainDisplay.setText(utf8Text("解析中..."), juce::dontSendNotification);
    else
        autoGainDisplay.setText(utf8Text("未解析"), juce::dontSendNotification);
}

juce::String CueEditorPanel::resolveArtistName(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};

    auto signature = file.getFullPathName()
        + "|" + juce::String(file.getLastModificationTime().toMilliseconds())
        + "|" + juce::String(file.getSize());

    if (artistCache.contains(signature))
        return artistCache[signature];

    auto artistName = AudioMetadata::readArtistName(file, formatManager);
    artistCache.set(signature, artistName);
    return artistName;
}

void CueEditorPanel::applyChangesToSelectedCue()
{
    if (isUpdatingFromModel)
        return;

    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    auto& cue = cueList.getCue(selectedIndex);
    cue.name = nameEditor.getText();
    cue.cueNumber = cueNumberEditor.getText();
    cue.gainDecibels = gainSlider.getValue();
    cue.fadeInSeconds = fadeInSlider.getValue();
    cue.fadeOutSeconds = fadeOutSlider.getValue();
    cue.waitSeconds = waitSlider.getValue();
    cue.autoAdvanceEnabled = autoAdvanceToggle.getToggleState();
    cue.loopEnabled = loopToggle.getToggleState();

    auto autoGain = loudnessCache.computeEffectiveGain(
        cue.audioFile, audioEngine.isAutoVolumeEnabled(), audioEngine.getAutoVolumeTargetLufs()).gainDecibels;
    audioEngine.updatePlayingCueGain(cue.id, cue.gainDecibels, autoGain);
    audioEngine.updatePlayingCueFadeDurations(cue.id, cue.fadeInSeconds, cue.fadeOutSeconds);

    cueList.sendChangeMessage();
}

void CueEditorPanel::browseForAudioFile()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    activeFileChooser = std::make_unique<juce::FileChooser>(
        utf8Text("オーディオファイルを選択"),
        juce::File(),
        AudioFileDrop::chooserPattern());

    activeFileChooser->launchAsync(juce::FileBrowserComponent::openMode, [this](const juce::FileChooser& chooser)
    {
        auto file = chooser.getResult();

        if (file == juce::File())
            return;

        auto currentSelectedIndex = cueList.getSelectedIndex();

        if (!juce::isPositiveAndBelow(currentSelectedIndex, cueList.getNumCues()))
            return;

        AudioFileDrop::assignAudioFile(cueList.getCue(currentSelectedIndex), file);
        cueList.sendChangeMessage();
    });
}

void CueEditorPanel::showColorPicker()
{
    auto selectedIndex = cueList.getSelectedIndex();

    if (!juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        return;

    auto colourSelector = std::make_unique<juce::ColourSelector>(
        juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace);

    colourSelector->setCurrentColour(cueList.getCue(selectedIndex).colorLabel);
    colourSelector->setSize(300, 300);
    colourSelector->addChangeListener(this);

    juce::CallOutBox::launchAsynchronously(std::move(colourSelector), colorButton.getScreenBounds(), nullptr);
}
