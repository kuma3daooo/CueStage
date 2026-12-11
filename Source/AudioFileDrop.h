#pragma once

#include "Cue.h"
#include "CueList.h"
#include "Utf8Text.h"

#include <algorithm>
#include <vector>

// エクスプローラなどからドロップされた音源やフォルダを、キュー追加・割り当てに使うための共通処理。
namespace AudioFileDrop
{
    inline juce::String interruptSubdirectoryName()
    {
        return utf8Text("割り込み");
    }

    struct CollectedMedia
    {
        juce::Array<juce::File> cueFiles;
        juce::Array<juce::File> interruptFiles;
        bool includedDirectory = false;

        bool isEmpty() const
        {
            return cueFiles.isEmpty() && interruptFiles.isEmpty();
        }
    };

    struct ImportResult
    {
        int insertedCueCount = 0;
        int skippedDuplicateCount = 0;
        bool interruptUpdated = false;
        juce::File appliedInterruptFile;
        int ignoredInterruptFileCount = 0;
    };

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

    inline juce::Array<juce::File> collectSortedAudioFilesInDirectory(const juce::File& directory)
    {
        juce::Array<juce::File> result;
        if (!directory.isDirectory())
            return result;

        std::vector<juce::File> children;
        for (const auto& child : directory.findChildFiles(juce::File::findFiles, false))
            if (isSupportedAudioFile(child))
                children.push_back(child);

        std::sort(children.begin(), children.end(), [](const juce::File& first, const juce::File& second)
        {
            auto nameOrder = first.getFileName().compareNatural(second.getFileName());
            if (nameOrder != 0)
                return nameOrder < 0;

            return first.getFullPathName().compareNatural(second.getFullPathName()) < 0;
        });

        for (const auto& child : children)
            result.addIfNotAlreadyThere(child);

        return result;
    }

    // フォルダ直下の対応音源を通常キュー候補として、
    // 直下の「割り込み」サブフォルダ内の対応音源を強制割り込み候補として収集する。
    inline CollectedMedia collectMediaFromDirectory(const juce::File& directory)
    {
        CollectedMedia media;
        if (!directory.isDirectory())
            return media;

        media.includedDirectory = true;
        media.cueFiles = collectSortedAudioFilesInDirectory(directory);

        const auto interruptDirName = interruptSubdirectoryName();
        for (const auto& childDir : directory.findChildFiles(juce::File::findDirectories, false))
        {
            if (childDir.getFileName() != interruptDirName)
                continue;

            for (const auto& interruptFile : collectSortedAudioFilesInDirectory(childDir))
                media.interruptFiles.addIfNotAlreadyThere(interruptFile);
        }

        return media;
    }

    inline CollectedMedia collectMediaFromPaths(const juce::StringArray& paths)
    {
        CollectedMedia media;

        for (const auto& path : paths)
        {
            auto file = fileFromDroppedPath(path);

            if (file.isDirectory())
            {
                auto dirMedia = collectMediaFromDirectory(file);
                media.includedDirectory = true;

                for (const auto& cueFile : dirMedia.cueFiles)
                    media.cueFiles.addIfNotAlreadyThere(cueFile);

                for (const auto& interruptFile : dirMedia.interruptFiles)
                    media.interruptFiles.addIfNotAlreadyThere(interruptFile);
            }
            else if (isSupportedAudioFile(file))
            {
                media.cueFiles.addIfNotAlreadyThere(file);
            }
        }

        return media;
    }

    inline juce::Array<juce::File> collectAudioFiles(const juce::StringArray& paths)
    {
        juce::Array<juce::File> audioFiles;

        for (const auto& path : paths)
        {
            auto file = fileFromDroppedPath(path);

            if (file.isDirectory())
            {
                for (const auto& child : collectSortedAudioFilesInDirectory(file))
                    audioFiles.addIfNotAlreadyThere(child);
            }
            else if (isSupportedAudioFile(file))
            {
                audioFiles.addIfNotAlreadyThere(file);
            }
        }

        return audioFiles;
    }

    inline bool cueListContainsAudioFile(const CueList& cueList, const juce::File& file)
    {
        if (file == juce::File())
            return false;

        for (int index = 0; index < cueList.getNumCues(); ++index)
        {
            const auto& existingFile = cueList.getCue(index).audioFile;
            if (existingFile != juce::File() && existingFile == file)
                return true;
        }

        return false;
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

    // 収集した通常キューと割り込み曲を CueList へ反映し、必要な場合のみ変更通知を1回送る。
    inline ImportResult applyCollectedMedia(CueList& cueList, const CollectedMedia& media,
                                            int insertIndex, bool skipDuplicates,
                                            const char* callerName)
    {
        ImportResult result;

        auto numCues = cueList.getNumCues();
        if (insertIndex < 0 || insertIndex > numCues)
            insertIndex = numCues;

        juce::Array<juce::File> filesToInsert;
        for (const auto& file : media.cueFiles)
        {
            if (skipDuplicates && cueListContainsAudioFile(cueList, file))
            {
                ++result.skippedDuplicateCount;
                continue;
            }

            filesToInsert.add(file);
        }

        result.insertedCueCount = insertAudioCues(cueList, filesToInsert, insertIndex);
        if (result.insertedCueCount > 0)
            cueList.setSelectedIndex(insertIndex);

        if (!media.interruptFiles.isEmpty())
        {
            const auto& interruptFile = media.interruptFiles.getReference(0);
            result.ignoredInterruptFileCount = media.interruptFiles.size() - 1;

            if (result.ignoredInterruptFileCount > 0)
            {
                juce::Logger::writeToLog(
                    utf8Text(callerName)
                    + utf8Text(": 「割り込み」フォルダ内に複数の対応音源が見つかったため先頭だけを設定します。count=")
                    + juce::String(media.interruptFiles.size())
                    + ", filePath=" + interruptFile.getFullPathName());
            }

            auto alreadySameInterrupt = cueList.getInterruptSourceKind() == CueList::InterruptSourceKind::file
                && cueList.getInterruptFile() == interruptFile;

            if (!alreadySameInterrupt)
            {
                result.interruptUpdated = true;
                result.appliedInterruptFile = interruptFile;
                // setInterruptFile 内で sendChangeMessage() が呼ばれるため、
                // キュー追加・選択更新の後に呼ぶことで変更通知を1回にまとめる。
                cueList.setInterruptFile(interruptFile);
            }
        }

        if (result.insertedCueCount > 0 && !result.interruptUpdated)
            cueList.sendChangeMessage();

        juce::Logger::writeToLog(
            utf8Text(callerName)
            + utf8Text(": 音源を取り込みました。inserted=") + juce::String(result.insertedCueCount)
            + ", skippedDuplicates=" + juce::String(result.skippedDuplicateCount)
            + ", interruptUpdated=" + juce::String(result.interruptUpdated ? "true" : "false")
            + (result.appliedInterruptFile != juce::File()
                ? ", interruptFile=" + result.appliedInterruptFile.getFullPathName()
                : juce::String()));

        return result;
    }

    inline void assignAudioFile(Cue& cue, const juce::File& file)
    {
        cue.audioFile = file;

        if (isPlaceholderCueName(cue.name))
            cue.name = file.getFileNameWithoutExtension();
    }

    inline void notifyNoSupportedAudio(const char* functionName, const juce::StringArray& paths,
                                       const juce::String& dialogTitle = utf8Text("音源のドロップ"))
    {
        auto pathText = paths.joinIntoString(", ");
        juce::Logger::writeToLog(
            utf8Text(functionName)
            + utf8Text(": 対応する音源ファイルが見つかりませんでした。paths=")
            + pathText);

        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            dialogTitle,
            utf8Text("対応する音源ファイルが見つかりませんでした。\n対応形式: WAV / AIFF / MP3 / M4A / MP4 / AAC / FLAC / OGG / OPUS\npaths=")
                + pathText);
    }

    inline void notifyAlreadyRegistered(const char* functionName, const juce::StringArray& paths,
                                        const juce::String& dialogTitle = utf8Text("フォルダの追加"))
    {
        auto pathText = paths.joinIntoString(", ");
        juce::Logger::writeToLog(
            utf8Text(functionName)
            + utf8Text(": 指定されたフォルダ内の対応音源はすでにすべて登録済みでした。paths=")
            + pathText);

        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::InfoIcon,
            dialogTitle,
            utf8Text("指定されたフォルダ内の対応音源はすでにすべてキューに登録済みです。\n")
                + pathText);
    }
}
