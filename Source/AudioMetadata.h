#pragma once

#include <JuceHeader.h>

// オーディオファイルのメタデータからアーティスト名などの情報を読み取るユーティリティ。
namespace AudioMetadata
{
    // オーディオファイルからアーティスト名を取得する。
    // 取得できない場合(メタデータなし・ファイル未存在など)は空文字を返す。
    juce::String readArtistName(const juce::File& file, juce::AudioFormatManager& formatManager);
}
