#pragma once

#include <JuceHeader.h>

// スマホブラウザから CueStage を本番操作するための内蔵 Web UI (HTML/CSS/JS) および PWA マニフェスト。
namespace RemoteWebUi
{
    juce::String getIndexHtml();
    juce::String getManifestJson();
}
