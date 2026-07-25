#pragma once

#include <JuceHeader.h>
#include "CueList.h"

// キューリストをプロジェクトファイル(JSON形式、拡張子 .cuestage)として
// 保存・読込するためのユーティリティ
namespace ProjectFile
{
    bool saveToFile(const CueList& cueList, const juce::File& file);
    bool loadFromFile(CueList& cueList, const juce::File& file);
}
