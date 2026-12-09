#pragma once

#include <JuceHeader.h>
#include "AudioEngine.h"
#include "CueList.h"
#include "LoudnessAnalyzer.h"
#include "WaveformDisplay.h"
#include "Utf8Text.h"

// 選択中のキューの詳細(名前・ゲイン・フェード・ループ・カラー)を編集するパネル
class CueEditorPanel : public juce::Component,
                        public juce::FileDragAndDropTarget,
                        public juce::ChangeListener
{
public:
    CueEditorPanel(CueList& cueListToEdit, AudioEngine& audioEngineToUse,
                   juce::AudioFormatManager& formatManagerToUse,
                   LoudnessCache& loudnessCacheToUse);
    ~CueEditorPanel() override;

    void resized() override;
    void paintOverChildren(juce::Graphics& g) override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void refreshLoudnessInfo();

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    void refreshFromSelectedCue();
    void applyChangesToSelectedCue();
    void showColorPicker();
    void browseForAudioFile();
    juce::String resolveArtistName(const juce::File& file);

    CueList& cueList;
    AudioEngine& audioEngine;
    juce::AudioFormatManager& formatManager;
    LoudnessCache& loudnessCache;

    juce::Label nameLabel { {}, utf8Text("名前") };
    juce::TextEditor nameEditor;

    juce::Label cueNumberLabel { {}, utf8Text("キュー番号") };
    juce::TextEditor cueNumberEditor;

    juce::Label fileLabel { {}, utf8Text("ファイル") };
    juce::TextEditor fileDisplay;
    juce::TextButton browseFileButton { utf8Text("選択...") };

    juce::Label artistLabel { {}, utf8Text("アーティスト") };
    juce::TextEditor artistDisplay;

    juce::Label gainLabel { {}, utf8Text("ゲイン(dB)") };
    juce::Slider gainSlider;

    juce::Label autoGainLabel { {}, utf8Text("自動音量補正") };
    juce::TextEditor autoGainDisplay;

    juce::Label fadeInLabel { {}, utf8Text("フェードイン(秒)") };
    juce::Slider fadeInSlider;

    juce::Label fadeOutLabel { {}, utf8Text("フェードアウト(秒)") };
    juce::Slider fadeOutSlider;

    juce::Label waitLabel { {}, utf8Text("待機時間(秒)") };
    juce::Slider waitSlider;

    juce::ToggleButton autoAdvanceToggle { utf8Text("終了後、次のキューを自動再生") };
    juce::ToggleButton loopToggle { utf8Text("ループ再生") };
    juce::TextButton colorButton { utf8Text("カラーラベル") };

    WaveformDisplay waveformDisplay;

    bool isUpdatingFromModel = false;
    bool fileDragActive = false;

    juce::HashMap<juce::String, juce::String> artistCache;
    std::unique_ptr<juce::FileChooser> activeFileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueEditorPanel)
};
