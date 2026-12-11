#include "CueListComponent.h"
#include "AudioFileDrop.h"
#include "Utf8Text.h"

CueListComponent::CueListComponent(CueList& cueListToDisplay, AudioEngine& audioEngineToUse,
                                   juce::AudioFormatManager& formatManagerToUse,
                                   LoudnessCache& loudnessCacheToUse)
    : cueList(cueListToDisplay),
      audioEngine(audioEngineToUse),
      formatManager(formatManagerToUse),
      loudnessCache(loudnessCacheToUse),
      table("cueListTable", this)
{
    auto& header = table.getHeader();
    header.addColumn(utf8Text("再生"), playingColumn, 46);
    header.addColumn("#", cueNumberColumn, 40);
    header.addColumn(utf8Text("名前"), nameColumn, 160);
    header.addColumn(utf8Text("色"), colorColumn, 40);
    header.addColumn(utf8Text("ゲイン"), gainColumn, 72);
    header.addColumn(utf8Text("自動補正"), autoGainColumn, 88);
    header.addColumn(utf8Text("フェード"), fadeColumn, 130);
    header.addColumn(utf8Text("ループ"), loopColumn, 60);
    header.addColumn(utf8Text("自動"), autoAdvanceColumn, 48);
    header.addColumn(utf8Text("長さ"), durationColumn, 72);

    table.setRowHeight(26);
    addAndMakeVisible(table);

    cueList.addChangeListener(this);
    rebuildDurations();

    // 再生状態の表示(●マーク)を随時更新するためのタイマー(1秒間に15回)
    startTimerHz(15);
}

double CueListComponent::readAudioFileDurationSeconds(juce::AudioFormatManager& formatManager, const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));

    if (reader == nullptr || reader->sampleRate <= 0.0)
    {
        juce::Logger::writeToLog(
            utf8Text("CueListComponent::readAudioFileDurationSeconds: 長さを取得できません。filePath=")
            + file.getFullPathName());
        return -1.0;
    }

    return static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
}

juce::String CueListComponent::formatDuration(double durationSeconds)
{
    if (durationSeconds < 0.0)
        return utf8Text("不明");

    auto roundedSeconds = juce::roundToInt(durationSeconds);
    if (roundedSeconds < 0)
        roundedSeconds = 0;

    auto hours = roundedSeconds / 3600;
    auto minutes = (roundedSeconds / 60) % 60;
    auto seconds = roundedSeconds % 60;

    if (hours > 0)
        return juce::String(hours) + ":"
            + juce::String(minutes).paddedLeft('0', 2) + ":"
            + juce::String(seconds).paddedLeft('0', 2);

    return juce::String(minutes) + ":" + juce::String(seconds).paddedLeft('0', 2);
}

juce::String CueListComponent::signatureForCue(const Cue& cue) const
{
    if (cue.audioFile == juce::File())
        return "wait:" + juce::String(cue.waitSeconds, 3);

    return "file:" + cue.audioFile.getFullPathName()
        + ":" + juce::String(cue.audioFile.getLastModificationTime().toMilliseconds());
}

void CueListComponent::rebuildDurations()
{
    juce::Array<double> newDurations;
    juce::StringArray newSignatures;
    double newTotalSeconds = 0.0;
    int newUnknownCount = 0;

    for (int index = 0; index < cueList.getNumCues(); ++index)
    {
        const auto& cue = cueList.getCue(index);
        auto signature = signatureForCue(cue);
        double durationSeconds = -1.0;

        if (index < rowDurationSignatures.size()
            && rowDurationSignatures[index] == signature
            && index < rowDurationSeconds.size())
        {
            durationSeconds = rowDurationSeconds[index];
        }
        else if (cue.audioFile == juce::File())
        {
            durationSeconds = juce::jmax(0.0, cue.waitSeconds);
        }
        else
        {
            durationSeconds = readAudioFileDurationSeconds(formatManager, cue.audioFile);
        }

        newDurations.add(durationSeconds);
        newSignatures.add(signature);

        if (durationSeconds >= 0.0)
            newTotalSeconds += durationSeconds;
        else
            ++newUnknownCount;
    }

    rowDurationSeconds = std::move(newDurations);
    rowDurationSignatures = std::move(newSignatures);
    totalIncludedDurationSeconds = newTotalSeconds;
    unknownDurationCount = newUnknownCount;

    auto totalText = utf8Text("合計 ") + formatDuration(totalIncludedDurationSeconds);
    if (unknownDurationCount > 0)
        totalText += utf8Text("    長さ不明 ") + juce::String(unknownDurationCount) + utf8Text(" 件は合計から除外");

    totalDurationText = totalText;
}

CueListComponent::~CueListComponent()
{
    cueList.removeChangeListener(this);
}

void CueListComponent::timerCallback()
{
    table.repaint();
}

void CueListComponent::resized()
{
    table.setBounds(getLocalBounds());
}

void CueListComponent::refreshLoudnessDisplay()
{
    table.repaint();
}

void CueListComponent::ensureSelectedRowHighlighted()
{
    auto selectedIndex = cueList.getSelectedIndex();
    if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues())
        && !table.isRowSelected(selectedIndex))
    {
        table.selectRow(selectedIndex, false, true);
    }

    table.repaint();
}

void CueListComponent::paintOverChildren(juce::Graphics& g)
{
    if (!fileDragActive)
        return;

    auto bounds = getLocalBounds();
    g.setColour(juce::Colours::orange);
    g.drawRect(bounds, 2);

    auto rowHeight = juce::jmax(1, table.getRowHeight());
    auto lineY = table.getHeaderHeight()
        + dropInsertIndex * rowHeight
        - table.getViewport()->getViewPositionY();
    lineY = juce::jlimit(table.getHeaderHeight(), getHeight(), lineY);

    g.setColour(juce::Colours::white);
    g.fillRect(0, lineY - 1, getWidth(), 3);

    auto message = utf8Text("ドロップしてキューを追加");
    auto textArea = bounds.withSizeKeepingCentre(juce::jmin(280, bounds.getWidth() - 16), 36);
    g.setColour(juce::Colour(0xee1a1a1a));
    g.fillRoundedRectangle(textArea.toFloat(), 6.0f);
    g.setColour(juce::Colours::white);
    g.setFont(16.0f);
    g.drawFittedText(message, textArea, juce::Justification::centred, 1);
}

int CueListComponent::getDropInsertIndex(int x, int y) const
{
    juce::ignoreUnused(x);

    auto headerHeight = table.getHeaderHeight();
    if (y < headerHeight)
        return 0;

    auto rowHeight = juce::jmax(1, table.getRowHeight());
    auto viewY = table.getViewport()->getViewPositionY();
    auto contentY = y - headerHeight + viewY;
    if (contentY < 0)
        return 0;

    auto row = contentY / rowHeight;
    auto remainder = contentY % rowHeight;
    auto insertIndex = row + (remainder > rowHeight / 2 ? 1 : 0);
    return juce::jlimit(0, cueList.getNumCues(), insertIndex);
}

void CueListComponent::updateFileDragPosition(int x, int y)
{
    auto newIndex = getDropInsertIndex(x, y);
    if (fileDragActive && newIndex == dropInsertIndex)
        return;

    fileDragActive = true;
    dropInsertIndex = newIndex;
    repaint();
}

juce::String CueListComponent::getTotalDurationText() const
{
    return totalDurationText;
}

juce::String CueListComponent::getCueDurationText(int rowIndex) const
{
    if (!juce::isPositiveAndBelow(rowIndex, rowDurationSeconds.size()))
        return utf8Text("不明");

    return formatDuration(rowDurationSeconds[rowIndex]);
}

int CueListComponent::getNumRows()
{
    return cueList.getNumCues();
}

void CueListComponent::paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected)
{
    juce::ignoreUnused(width, height);

    if (rowIsSelected)
        g.fillAll(juce::Colours::dodgerblue.withAlpha(0.35f));
    else
        g.fillAll(rowNumber % 2 == 0 ? juce::Colour(0xff2f2f2f) : juce::Colour(0xff272727));

    if (juce::isPositiveAndBelow(rowNumber, cueList.getNumCues())
        && audioEngine.isCuePlaying(cueList.getCue(rowNumber).id))
    {
        g.fillAll(juce::Colours::limegreen.withAlpha(0.18f));
    }
}

void CueListComponent::paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected)
{
    juce::ignoreUnused(rowIsSelected);

    if (!juce::isPositiveAndBelow(rowNumber, cueList.getNumCues()))
        return;

    const auto& cue = cueList.getCue(rowNumber);

    g.setColour(juce::Colours::white);
    g.setFont(14.0f);

    switch (columnId)
    {
        case playingColumn:
        {
            auto circleDiameter = (float) height - 12.0f;
            auto circleArea = juce::Rectangle<float>(circleDiameter, circleDiameter)
                                   .withCentre(juce::Point<float>((float) width * 0.5f, (float) height * 0.5f));

            if (audioEngine.isCuePlaying(cue.id))
            {
                g.setColour(juce::Colours::limegreen);
                g.fillEllipse(circleArea);
            }
            else
            {
                g.setColour(juce::Colours::grey.withAlpha(0.6f));
                g.drawEllipse(circleArea, 1.5f);
            }
            break;
        }

        case cueNumberColumn:
            g.drawText(cue.cueNumber, 4, 0, width - 8, height, juce::Justification::centredLeft);
            break;

        case nameColumn:
            g.drawText(cue.name, 4, 0, width - 8, height, juce::Justification::centredLeft);
            break;

        case colorColumn:
        {
            auto swatchArea = juce::Rectangle<int>(0, 0, width, height).reduced(8);
            g.setColour(cue.colorLabel);
            g.fillRoundedRectangle(swatchArea.toFloat(), 3.0f);
            break;
        }

        case gainColumn:
            g.drawText(juce::String(cue.gainDecibels, 1) + " dB", 4, 0, width - 8, height, juce::Justification::centredLeft);
            break;

        case autoGainColumn:
        {
            if (cue.audioFile == juce::File())
            {
                g.setColour(juce::Colours::grey);
                g.drawText("-", 4, 0, width - 8, height, juce::Justification::centredLeft);
                break;
            }

            LoudnessMeasurement measurement;
            if (loudnessCache.getMeasurement(cue.audioFile, measurement))
            {
                if (!measurement.valid)
                {
                    g.setColour(juce::Colours::grey);
                    g.drawText("---", 4, 0, width - 8, height, juce::Justification::centredLeft);
                }
                else if (measurement.isSilent)
                {
                    g.setColour(juce::Colours::grey);
                    g.drawText(utf8Text("無音"), 4, 0, width - 8, height, juce::Justification::centredLeft);
                }
                else
                {
                    auto norm = LoudnessAnalyzer::calculateNormalizationGain(
                        measurement, audioEngine.getAutoVolumeTargetLufs());
                    auto sign = norm.gainDecibels >= 0.0 ? "+" : "";
                    auto text = juce::String(sign) + juce::String(norm.gainDecibels, 1) + " dB";
                    if (norm.peakLimited)
                        text += "*";

                    if (audioEngine.isAutoVolumeEnabled())
                    {
                        g.setColour(norm.peakLimited ? juce::Colour(0xffffc470) : juce::Colour(0xff8ad8ff));
                        g.drawText(text, 4, 0, width - 8, height, juce::Justification::centredLeft);
                    }
                    else
                    {
                        g.setColour(juce::Colours::grey);
                        g.drawText("(" + text + ")", 4, 0, width - 8, height, juce::Justification::centredLeft);
                    }
                }
            }
            else if (loudnessCache.isFilePending(cue.audioFile))
            {
                g.setColour(juce::Colours::lightgrey.withAlpha(0.75f));
                g.drawText(utf8Text("解析中..."), 4, 0, width - 8, height, juce::Justification::centredLeft);
            }
            else
            {
                g.setColour(juce::Colours::grey);
                g.drawText("---", 4, 0, width - 8, height, juce::Justification::centredLeft);
            }
            break;
        }

        case fadeColumn:
            if (cue.audioFile == juce::File())
                g.drawText(utf8Text("待機 ") + juce::String(cue.waitSeconds, 1) + "s",
                           4, 0, width - 8, height, juce::Justification::centredLeft);
            else
                g.drawText("in " + juce::String(cue.fadeInSeconds, 1) + "s / out " + juce::String(cue.fadeOutSeconds, 1) + "s",
                           4, 0, width - 8, height, juce::Justification::centredLeft);
            break;

        case loopColumn:
            g.drawText(cue.loopEnabled ? utf8Text("あり") : utf8Text("なし"), 4, 0, width - 8, height, juce::Justification::centredLeft);
            break;

        case autoAdvanceColumn:
            if (cue.autoAdvanceEnabled)
            {
                g.setColour(juce::Colours::limegreen.withAlpha(0.9f));
                g.drawText(utf8Text("→"), 0, 0, width, height, juce::Justification::centred);
            }
            break;

        case durationColumn:
        {
            auto durationSeconds = rowNumber < rowDurationSeconds.size()
                ? rowDurationSeconds[rowNumber]
                : -1.0;
            g.drawText(formatDuration(durationSeconds), 4, 0, width - 8, height, juce::Justification::centredLeft);
            break;
        }

        default:
            break;
    }
}

void CueListComponent::cellClicked(int rowNumber, int columnId, const juce::MouseEvent& event)
{
    juce::ignoreUnused(columnId, event);

    if (juce::isPositiveAndBelow(rowNumber, cueList.getNumCues()))
    {
        cueList.setSelectedIndex(rowNumber);
        cueList.sendChangeMessage();
    }
}

void CueListComponent::cellDoubleClicked(int rowNumber, int columnId, const juce::MouseEvent& event)
{
    juce::ignoreUnused(columnId, event);

    if (onCuePlayRequested != nullptr && juce::isPositiveAndBelow(rowNumber, cueList.getNumCues()))
        onCuePlayRequested(rowNumber);
}

void CueListComponent::selectedRowsChanged(int lastRowSelected)
{
    // 矢印キーなどテーブル自身の操作で選択行が変わったときも、CueList側の選択状態と同期させる
    if (juce::isPositiveAndBelow(lastRowSelected, cueList.getNumCues())
        && cueList.getSelectedIndex() != lastRowSelected)
    {
        cueList.setSelectedIndex(lastRowSelected);
        cueList.sendChangeMessage();
    }
}

bool CueListComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    return AudioFileDrop::dragContainsAudio(files);
}

void CueListComponent::fileDragEnter(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(files);
    updateFileDragPosition(x, y);
}

void CueListComponent::fileDragMove(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(files);
    updateFileDragPosition(x, y);
}

void CueListComponent::fileDragExit(const juce::StringArray& files)
{
    juce::ignoreUnused(files);

    if (!fileDragActive)
        return;

    fileDragActive = false;
    repaint();
}

void CueListComponent::filesDropped(const juce::StringArray& files, int x, int y)
{
    auto insertIndex = getDropInsertIndex(x, y);
    fileDragActive = false;
    repaint();

    auto media = AudioFileDrop::collectMediaFromPaths(files);
    if (media.isEmpty())
    {
        AudioFileDrop::notifyNoSupportedAudio("CueListComponent::filesDropped", files);
        return;
    }

    auto result = AudioFileDrop::applyCollectedMedia(
        cueList, media, insertIndex, media.includedDirectory, "CueListComponent::filesDropped");

    if (media.includedDirectory && result.insertedCueCount == 0 && !result.interruptUpdated)
        AudioFileDrop::notifyAlreadyRegistered("CueListComponent::filesDropped", files, utf8Text("音源のドロップ"));
}

void CueListComponent::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    juce::ignoreUnused(source);
    rebuildDurations();
    refreshTableContent();
}

void CueListComponent::refreshTableContent()
{
    table.updateContent();

    auto selectedIndex = cueList.getSelectedIndex();
    if (juce::isPositiveAndBelow(selectedIndex, cueList.getNumCues()))
        table.selectRow(selectedIndex, false, true);

    table.repaint();
}
