#pragma once

#include <JuceHeader.h>
#include "NetworkSyncManager.h"

// スマホリモート操作および複数 PC 間キュー同期の設定ウィンドウ。
// ホスト時の接続 URL・QR コード・PIN 認証・接続中端末一覧、およびフォロワー時の親 PC 接続設定を管理する。
class NetworkSyncDialog : public juce::DialogWindow
{
public:
    explicit NetworkSyncDialog(NetworkSyncManager& managerToUse);
    ~NetworkSyncDialog() override;

    void refreshStatus();
    void closeButtonPressed() override;

private:
    class Content;
    Content* contentPtr = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NetworkSyncDialog)
};
