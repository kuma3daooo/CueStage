#pragma once

#include <JuceHeader.h>
#include <vector>

// 外部ライブラリ不要の QR コード生成クラス (ISO/IEC 18004, Byte モード, 誤り訂正レベル M, Version 1〜10)。
// スマホ接続用 URL (最大 213 バイト) をそのまま画面に描画してカメラで読み取れる。
class QrCodeGenerator
{
public:
    bool encodeText(const juce::String& textUtf8);

    bool isValid() const { return moduleCount > 0; }
    int getSize() const { return moduleCount; }
    bool getModule(int x, int y) const;

    // 指定領域内にクワイエットゾーン付きで鮮明に描画する
    void paint(juce::Graphics& g, juce::Rectangle<int> bounds) const;

private:
    int moduleCount = 0;
    std::vector<uint8_t> modules;
};
