#include "CueListComponent.h"
#include "Utf8Text.h"

namespace
{
    bool isSupportedAudioFile(const juce::File& file)
    {
        return file.hasFileExtension("wav;aiff;aif;mp3;m4a;mp4;aac");
    }
}

CueListComponent::CueListComponent(CueList& cueListToDisplay, AudioEngine& audioEngineToUse)
    : cueList(cueListToDisplay),
      audioEngine(audioEngineToUse),
      table("cueListTable", this)
{
    auto& header = table.getHeader();
    header.addColumn(utf8Text("再生"), playingColumn, 46);
    header.addColumn("#", cueNumberColumn, 40);
    header.addColumn(utf8Text("名前"), nameColumn, 220);
    header.addColumn(utf8Text("色"), colorColumn, 40);
    header.addColumn(utf8Text("ゲイン"), gainColumn, 80);
    header.addColumn(utf8Text("フェード"), fadeColumn, 130);
    header.addColumn(utf8Text("ループ"), loopColumn, 60);
    header.addColumn(utf8Text("自動"), autoAdvanceColumn, 48);

    table.setRowHeight(26);
    addAndMakeVisible(table);

    cueList.addChangeListener(this);

    // 再生状態の表示(●マーク)を随時更新するためのタイマー(1秒間に15回)
    startTimerHz(15);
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
    for (auto& path : files)
        if (isSupportedAudioFile(juce::File(path)))
            return true;

    return false;
}

void CueListComponent::filesDropped(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(x, y);

    bool anyCueAdded = false;

    for (auto& path : files)
    {
        juce::File file(path);

        if (!isSupportedAudioFile(file))
            continue;

        Cue newCue;
        newCue.name = file.getFileNameWithoutExtension();
        newCue.cueNumber = juce::String(cueList.getNumCues() + 1);
        newCue.audioFile = file;

        cueList.addCue(newCue);
        anyCueAdded = true;
    }

    if (anyCueAdded)
        cueList.sendChangeMessage();
}

void CueListComponent::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    juce::ignoreUnused(source);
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
