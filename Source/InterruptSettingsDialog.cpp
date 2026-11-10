#include "InterruptSettingsDialog.h"
#include "AudioFileDrop.h"
#include "CueList.h"
#include "Utf8Text.h"

namespace
{
    class InterruptSettingsComponent : public juce::Component,
                                       public juce::FileDragAndDropTarget
    {
    public:
        explicit InterruptSettingsComponent(CueList& cueListToEdit)
            : cueList(cueListToEdit)
        {
            addAndMakeVisible(modeLabel);
            addAndMakeVisible(modeCombo);
            addAndMakeVisible(cueLabel);
            addAndMakeVisible(cueCombo);
            addAndMakeVisible(fileLabel);
            addAndMakeVisible(fileDisplay);
            addAndMakeVisible(browseButton);
            addAndMakeVisible(okButton);
            addAndMakeVisible(cancelButton);

            modeLabel.setText(utf8Text("割り込み曲"), juce::dontSendNotification);
            cueLabel.setText(utf8Text("キュー"), juce::dontSendNotification);
            fileLabel.setText(utf8Text("ファイル"), juce::dontSendNotification);
            browseButton.setButtonText(utf8Text("参照..."));
            okButton.setButtonText(utf8Text("決定"));
            cancelButton.setButtonText(utf8Text("キャンセル"));

            fileDisplay.setReadOnly(true);

            modeCombo.addItem(utf8Text("未設定"), modeNone);
            modeCombo.addItem(utf8Text("キューから選ぶ"), modeCue);
            modeCombo.addItem(utf8Text("ファイルを指定"), modeFile);

            rebuildCueItems();
            restoreCurrentSetting();

            modeCombo.onChange = [this] { updateFieldVisibility(); };
            browseButton.onClick = [this] { browseForFile(); };
            okButton.onClick = [this] { applyAndClose(); };
            cancelButton.onClick = [this] { closeDialog(); };

            updateFieldVisibility();
            setSize(560, 168);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(12);

            auto row = area.removeFromTop(28);
            modeLabel.setBounds(row.removeFromLeft(90));
            modeCombo.setBounds(row);
            area.removeFromTop(8);

            row = area.removeFromTop(28);
            cueLabel.setBounds(row.removeFromLeft(90));
            cueCombo.setBounds(row);
            area.removeFromTop(8);

            row = area.removeFromTop(28);
            fileLabel.setBounds(row.removeFromLeft(90));
            browseButton.setBounds(row.removeFromRight(80));
            row.removeFromRight(4);
            fileDisplay.setBounds(row);
            area.removeFromTop(12);

            row = area.removeFromTop(28);
            cancelButton.setBounds(row.removeFromRight(110));
            row.removeFromRight(8);
            okButton.setBounds(row.removeFromRight(110));
        }

        void paintOverChildren(juce::Graphics& g) override
        {
            if (!fileDragActive)
                return;

            auto bounds = getLocalBounds();
            g.setColour(juce::Colours::orange.withAlpha(0.16f));
            g.fillRect(bounds);
            g.setColour(juce::Colours::orange);
            g.drawRect(bounds, 2);

            auto textArea = bounds.withSizeKeepingCentre(juce::jmin(320, bounds.getWidth() - 16), 36);
            g.setColour(juce::Colour(0xee1a1a1a));
            g.fillRoundedRectangle(textArea.toFloat(), 6.0f);
            g.setColour(juce::Colours::white);
            g.setFont(15.0f);
            g.drawFittedText(utf8Text("ドロップして割り込み音源を設定"), textArea, juce::Justification::centred, 1);
        }

        bool isInterestedInFileDrag(const juce::StringArray& files) override
        {
            return AudioFileDrop::dragContainsAudio(files);
        }

        void fileDragEnter(const juce::StringArray& files, int x, int y) override
        {
            juce::ignoreUnused(files, x, y);

            if (fileDragActive)
                return;

            fileDragActive = true;
            repaint();
        }

        void fileDragExit(const juce::StringArray& files) override
        {
            juce::ignoreUnused(files);

            if (!fileDragActive)
                return;

            fileDragActive = false;
            repaint();
        }

        void filesDropped(const juce::StringArray& files, int x, int y) override
        {
            juce::ignoreUnused(x, y);
            fileDragActive = false;
            repaint();

            auto audioFiles = AudioFileDrop::collectAudioFiles(files);
            if (audioFiles.isEmpty())
            {
                AudioFileDrop::notifyNoSupportedAudio("InterruptSettingsDialog::filesDropped", files);
                return;
            }

            if (audioFiles.size() > 1)
            {
                juce::Logger::writeToLog(
                    utf8Text("InterruptSettingsDialog::filesDropped: 複数の音源がドロップされたため先頭だけを使います。count=")
                    + juce::String(audioFiles.size())
                    + ", filePath=" + audioFiles.getReference(0).getFullPathName());
            }

            fileDisplay.setText(audioFiles.getReference(0).getFullPathName(), juce::dontSendNotification);
            modeCombo.setSelectedId(modeFile, juce::dontSendNotification);
            updateFieldVisibility();
        }

    private:
        enum ModeItemId
        {
            modeNone = 1,
            modeCue,
            modeFile
        };

        void rebuildCueItems()
        {
            cueIds.clear();
            cueCombo.clear(juce::dontSendNotification);

            for (int index = 0; index < cueList.getNumCues(); ++index)
            {
                const auto& cue = cueList.getCue(index);
                cueIds.add(cue.id);
                auto label = cue.cueNumber + "  " + cue.name;
                cueCombo.addItem(label, index + 1);
            }
        }

        void restoreCurrentSetting()
        {
            switch (cueList.getInterruptSourceKind())
            {
                case CueList::InterruptSourceKind::cue:
                    modeCombo.setSelectedId(modeCue, juce::dontSendNotification);
                    selectCueId(cueList.getInterruptCueId());
                    break;

                case CueList::InterruptSourceKind::file:
                    modeCombo.setSelectedId(modeFile, juce::dontSendNotification);
                    fileDisplay.setText(cueList.getInterruptFile().getFullPathName(), juce::dontSendNotification);
                    break;

                case CueList::InterruptSourceKind::none:
                    modeCombo.setSelectedId(modeNone, juce::dontSendNotification);
                    break;
            }

            if (modeCombo.getSelectedId() == 0)
                modeCombo.setSelectedId(modeNone, juce::dontSendNotification);

            if (cueCombo.getSelectedId() == 0 && cueCombo.getNumItems() > 0)
                cueCombo.setSelectedItemIndex(0, juce::dontSendNotification);
        }

        void selectCueId(const juce::String& cueId)
        {
            auto index = cueIds.indexOf(cueId);
            if (index >= 0)
                cueCombo.setSelectedId(index + 1, juce::dontSendNotification);
        }

        void updateFieldVisibility()
        {
            auto mode = modeCombo.getSelectedId();
            auto cueEnabled = mode == modeCue;
            auto fileEnabled = mode == modeFile;

            cueLabel.setEnabled(cueEnabled);
            cueCombo.setEnabled(cueEnabled);
            fileLabel.setEnabled(fileEnabled);
            fileDisplay.setEnabled(fileEnabled);
            browseButton.setEnabled(fileEnabled);
        }

        void browseForFile()
        {
            auto startDirectory = juce::File(fileDisplay.getText()).getParentDirectory();
            if (!startDirectory.isDirectory())
                startDirectory = juce::File();

            activeFileChooser = std::make_unique<juce::FileChooser>(
                utf8Text("割り込みに使うオーディオファイルを選択"),
                startDirectory,
                AudioFileDrop::chooserPattern());

            activeFileChooser->launchAsync(juce::FileBrowserComponent::openMode, [this](const juce::FileChooser& chooser)
            {
                auto file = chooser.getResult();
                if (file == juce::File())
                    return;

                fileDisplay.setText(file.getFullPathName(), juce::dontSendNotification);
                modeCombo.setSelectedId(modeFile, juce::dontSendNotification);
                updateFieldVisibility();
            });
        }

        void applyAndClose()
        {
            auto mode = modeCombo.getSelectedId();

            if (mode == modeCue)
            {
                auto selectedIndex = cueCombo.getSelectedItemIndex();
                if (!juce::isPositiveAndBelow(selectedIndex, cueIds.size()))
                {
                    juce::Logger::writeToLog(
                        utf8Text("InterruptSettingsDialog::applyAndClose: キューが選択されていません。numCues=")
                        + juce::String(cueList.getNumCues()));
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        utf8Text("割り込み設定"),
                        utf8Text("キューを選択してください。"));
                    return;
                }

                cueList.setInterruptCue(cueIds[selectedIndex]);
            }
            else if (mode == modeFile)
            {
                auto file = juce::File(fileDisplay.getText());
                if (!file.existsAsFile())
                {
                    juce::Logger::writeToLog(
                        utf8Text("InterruptSettingsDialog::applyAndClose: 指定ファイルが存在しません。filePath=")
                        + file.getFullPathName());
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        utf8Text("割り込み設定"),
                        utf8Text("ファイルが見つかりません。\nfilePath=") + file.getFullPathName());
                    return;
                }

                cueList.setInterruptFile(file);
            }
            else
            {
                cueList.clearInterruptSource();
            }

            closeDialog();
        }

        void closeDialog()
        {
            if (auto* dialogWindow = findParentComponentOfClass<juce::DialogWindow>())
                dialogWindow->exitModalState(0);
        }

        CueList& cueList;
        juce::StringArray cueIds;

        juce::Label modeLabel;
        juce::ComboBox modeCombo;
        juce::Label cueLabel;
        juce::ComboBox cueCombo;
        juce::Label fileLabel;
        juce::TextEditor fileDisplay;
        juce::TextButton browseButton;
        juce::TextButton okButton;
        juce::TextButton cancelButton;
        std::unique_ptr<juce::FileChooser> activeFileChooser;
        bool fileDragActive = false;
    };
}

void InterruptSettingsDialog::show(CueList& cueList)
{
    auto content = std::make_unique<InterruptSettingsComponent>(cueList);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(content.release());
    options.dialogTitle = utf8Text("強制割り込みの設定");
    options.dialogBackgroundColour = juce::Colour(0xff2a2a2a);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;

    options.launchAsync();
}
