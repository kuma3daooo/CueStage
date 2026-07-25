#pragma once

#include <JuceHeader.h>

// MSVCで /utf-8 コンパイラオプションを指定すると、ソースコード中の文字列リテラルは
// 実行時にもUTF-8のバイト列としてバイナリに埋め込まれる。
// しかし juce::String(const char*) の暗黙変換はUTF-8であることを保証しないため、
// 日本語などの非ASCII文字を含む文字列リテラルをjuce::Stringへ変換する際は、
// 必ずこの関数を通して juce::String::fromUTF8() で明示的に変換すること。
inline juce::String utf8Text(const char* utf8Bytes)
{
    return juce::String::fromUTF8(utf8Bytes);
}
