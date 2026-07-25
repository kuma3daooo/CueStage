#include "ProjectFile.h"
#include "Utf8Text.h"

namespace ProjectFile
{
    bool saveToFile(const CueList& cueList, const juce::File& file)
    {
        auto jsonText = juce::JSON::toString(cueList.toVar());

        if (!file.replaceWithText(jsonText))
        {
            juce::Logger::writeToLog(
                utf8Text("ProjectFile::saveToFile: プロジェクトファイルの書き込みに失敗しました。")
                + " filePath=" + file.getFullPathName());
            return false;
        }

        return true;
    }

    bool loadFromFile(CueList& cueList, const juce::File& file)
    {
        if (!file.existsAsFile())
        {
            juce::Logger::writeToLog(
                utf8Text("ProjectFile::loadFromFile: 指定されたプロジェクトファイルが存在しません。")
                + " filePath=" + file.getFullPathName());
            return false;
        }

        auto parsedVar = juce::JSON::parse(file.loadFileAsString());

        if (parsedVar.isVoid())
        {
            juce::Logger::writeToLog(
                utf8Text("ProjectFile::loadFromFile: プロジェクトファイルのJSON解析に失敗しました。")
                + " filePath=" + file.getFullPathName());
            return false;
        }

        cueList.restoreFromVar(parsedVar);
        return true;
    }
}
