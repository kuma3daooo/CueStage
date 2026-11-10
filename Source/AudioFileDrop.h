#pragma once

#include "Cue.h"
#include "CueList.h"
#include "Utf8Text.h"

#include <algorithm>
#include <vector>

// エクスプローラなどからドロップされた音源を、キュー追加・割り当てに使うための共通処理。
namespace AudioFileDrop
{
    inline const char* chooserPattern()
    {
        return "*.wav;*.aiff;*.aif;*.mp3;*.m4a;*.mp4;*.aac;*.flac;*.ogg;*.opus";
    }

    inline bool hasSupportedExtension(const juce::File& file)
    {
        return file.hasFileExtension("wav;aiff;aif;mp3;m4a;mp4;aac;flac;ogg;opus");
    }

    inline juce::File fileFromDroppedPath(const juce::String& path)
    {
        return juce::File(path.trim().unquoted());
    }

    inline bool isSupportedAudioFile(const juce::File& file)
    {
        return file.existsAsFile() && hasSupportedExtension(file);
    }

    inline bool isPlaceholderCueName(const juce::String& name)
    {
        return name.isEmpty()
            || name == utf8Text("新規キュー")
            || name == utf8Text("待機");
    }

    inline bool dragContainsAudio(const juce::StringArray& paths)
    {
        for (const auto& path : paths)
        {
            auto file = fileFromDroppedPath(path);
            if (hasSupportedExtension(file) || file.isDirectory())
                return true;
        }

        return false;
    }

    inline juce::Array<juce::File> collectAudioFiles(const juce::StringArray& paths)
    {
        juce::Array<juce::File> audioFiles;

        for (const auto& path : paths)
        {
            auto file = fileFromDroppedPath(path);

            if (file.isDirectory())
            {
                std::vector<juce::File> children;

                for (const auto& child : file.findChildFiles(juce::File::findFiles, false))
                    if (isSupportedAudioFile(child))
                        children.push_back(child);

                std::sort(children.begin(), children.end(), [](const juce::File& first, const juce::File& second)
                {
                    return first.getFullPathName().compareNatural(second.getFullPathName()) < 0;
                });

                for (const auto& child : children)
                    audioFiles.addIfNotAlreadyThere(child);
            }
            else if (isSupportedAudioFile(file))
            {
                audioFiles.addIfNotAlreadyThere(file);
            }
        }

        return audioFiles;
    }

    // 通知は出さない。挿入した件数を返す。
    inline int insertAudioCues(CueList& cueList, const juce::Array<juce::File>& files, int insertIndex)
    {
        if (files.isEmpty())
            return 0;

        auto numCues = cueList.getNumCues();
        if (insertIndex < 0 || insertIndex > numCues)
            insertIndex = numCues;

        for (int index = 0; index < files.size(); ++index)
        {
            const auto& file = files.getReference(index);

            Cue newCue;
            newCue.name = file.getFileNameWithoutExtension();
            newCue.cueNumber = juce::String(cueList.getNumCues() + 1);
            newCue.audioFile = file;
            cueList.addCue(newCue, insertIndex + index);
        }

        return files.size();
    }

    inline void assignAudioFile(Cue& cue, const juce::File& file)
    {
        cue.audioFile = file;

        if (isPlaceholderCueName(cue.name))
            cue.name = file.getFileNameWithoutExtension();
    }

    inline void notifyNoSupportedAudio(const char* functionName, const juce::StringArray& paths)
    {
        auto pathText = paths.joinIntoString(", ");
        juce::Logger::writeToLog(
            utf8Text(functionName)
            + utf8Text(": 対応する音源ファイルが見つかりませんでした。paths=")
            + pathText);

        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            utf8Text("音源のドロップ"),
            utf8Text("対応する音源ファイルが見つかりませんでした。\n対応形式: WAV / AIFF / MP3 / M4A / MP4 / AAC / FLAC / OGG / OPUS\npaths=")
                + pathText);
    }
}
