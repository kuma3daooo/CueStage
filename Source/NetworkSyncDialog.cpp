#include "NetworkSyncDialog.h"
#include "NetworkProtocol.h"
#include "QrCodeGenerator.h"
#include "Utf8Text.h"

class NetworkSyncDialog::Content : public juce::Component,
                                   private juce::Timer
{
public:
    explicit Content(NetworkSyncManager& managerToUse)
        : manager(managerToUse)
    {
        configureHeading(modeHeading, utf8Text("動作モード"));
        configureHeading(hostHeading, utf8Text("ホスト設定 (スマホ操作 / 親 PC)"));
        configureHeading(followerHeading, utf8Text("フォロワー設定 (子機 PC として親 PC に同期)"));

        modeCombo.addItem(utf8Text("オフ (ネットワーク無効)"), 1);
        modeCombo.addItem(utf8Text("ホスト (スマホ操作・子機 PC を受け付け)"), 2);
        modeCombo.addItem(utf8Text("フォロワー (親 PC の再生に同期)"), 3);
        modeCombo.onChange = [this] { updateSectionVisibility(); updateQrPreview(); };

        applyButton.setButtonText(utf8Text("設定を適用"));
        applyButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e5bb8));
        applyButton.onClick = [this] { applyFromControls(); };

        statusLabel.setJustificationType(juce::Justification::centredLeft);
        statusLabel.setFont(juce::FontOptions(14.0f));
        errorLabel.setJustificationType(juce::Justification::centredLeft);
        errorLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff8a8a));
        errorLabel.setFont(juce::FontOptions(13.0f));

        hostPortLabel.setText(utf8Text("ポート"), juce::dontSendNotification);
        hostPortLabel.setJustificationType(juce::Justification::centredRight);
        hostPortEditor.setInputRestrictions(5, "0123456789");
        hostPortEditor.onTextChange = [this] { updateQrPreview(); };

        hostIpLabel.setText(utf8Text("LAN IP"), juce::dontSendNotification);
        hostIpLabel.setJustificationType(juce::Justification::centredRight);
        hostIpCombo.onChange = [this] { updateQrPreview(); };

        refreshIpsButton.setButtonText(utf8Text("再取得"));
        refreshIpsButton.onClick = [this] { populateIpList(); updateQrPreview(); };

        pinEnabledToggle.setButtonText(utf8Text("PIN 認証を有効にする (誤操作防止)"));
        pinEnabledToggle.onClick = [this] { updateSectionVisibility(); updateQrPreview(); };

        pinLabel.setText("PIN", juce::dontSendNotification);
        pinLabel.setJustificationType(juce::Justification::centredRight);
        pinEditor.setInputRestrictions(12);
        pinEditor.onTextChange = [this] { updateQrPreview(); };

        generatePinButton.setButtonText(utf8Text("ランダム生成"));
        generatePinButton.onClick = [this]
        {
            pinEditor.setText(NetworkSyncManager::generateRandomPin(), juce::sendNotification);
        };

        urlLabel.setText(utf8Text("接続 URL"), juce::dontSendNotification);
        urlLabel.setJustificationType(juce::Justification::centredRight);
        urlEditor.setReadOnly(true);

        copyUrlButton.setButtonText(utf8Text("コピー"));
        copyUrlButton.onClick = [this]
        {
            juce::SystemClipboard::copyTextToClipboard(urlEditor.getText());
            copyUrlButton.setButtonText(utf8Text("コピー済"));
            juce::Component::SafePointer<Content> safeThis(this);
            juce::Timer::callAfterDelay(1200, [safeThis]
            {
                if (safeThis != nullptr)
                    safeThis->copyUrlButton.setButtonText(utf8Text("コピー"));
            });
        };

        clientsInfoLabel.setJustificationType(juce::Justification::topLeft);
        clientsInfoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        clientsInfoLabel.setFont(juce::FontOptions(13.0f));

        firewallHintLabel.setText(
            utf8Text("※ スマホと同じ Wi-Fi (LAN) に接続し、QR コードを読み取るか URL をブラウザで開いてください。接続できない場合は Windows ファイアウォールでプライベートネットワークの通信を許可してください。"),
            juce::dontSendNotification);
        firewallHintLabel.setJustificationType(juce::Justification::topLeft);
        firewallHintLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        firewallHintLabel.setFont(juce::FontOptions(12.5f));

        followerHostLabel.setText(utf8Text("親 PC の IP"), juce::dontSendNotification);
        followerHostLabel.setJustificationType(juce::Justification::centredRight);

        followerPortLabel.setText(utf8Text("ポート"), juce::dontSendNotification);
        followerPortLabel.setJustificationType(juce::Justification::centredRight);
        followerPortEditor.setInputRestrictions(5, "0123456789");

        followerPinLabel.setText("PIN", juce::dontSendNotification);
        followerPinLabel.setJustificationType(juce::Justification::centredRight);

        followerSyncVolumeToggle.setButtonText(utf8Text("親 PC のマスター音量・ミュートも同期する"));
        followerMetricsLabel.setJustificationType(juce::Justification::topLeft);
        followerMetricsLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        followerMetricsLabel.setFont(juce::FontOptions(13.0f));

        for (auto* comp : std::initializer_list<juce::Component*> {
                 &modeHeading, &modeCombo, &applyButton, &statusLabel, &errorLabel,
                 &hostHeading, &hostPortLabel, &hostPortEditor, &hostIpLabel, &hostIpCombo, &refreshIpsButton,
                 &pinEnabledToggle, &pinLabel, &pinEditor, &generatePinButton,
                 &urlLabel, &urlEditor, &copyUrlButton, &clientsInfoLabel, &firewallHintLabel,
                 &followerHeading, &followerHostLabel, &followerHostEditor,
                 &followerPortLabel, &followerPortEditor, &followerPinLabel, &followerPinEditor,
                 &followerSyncVolumeToggle, &followerMetricsLabel })
        {
            addAndMakeVisible(comp);
        }

        loadFromManager();
        refreshStatus();
        startTimerHz(1);
        setSize(680, 620);
    }

    ~Content() override
    {
        stopTimer();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff262626));

        if (!qrBounds.isEmpty() && modeCombo.getSelectedId() == 2)
        {
            g.setColour(juce::Colour(0xff1b1b1b));
            g.fillRoundedRectangle(qrBounds.toFloat(), 8.0f);
            g.setColour(juce::Colour(0xff424242));
            g.drawRoundedRectangle(qrBounds.toFloat(), 8.0f, 1.0f);

            auto inner = qrBounds.reduced(8);
            auto caption = inner.removeFromBottom(20);
            qrCode.paint(g, inner);
            g.setColour(juce::Colours::lightgrey);
            g.setFont(juce::FontOptions(12.0f));
            g.drawText(utf8Text("スマホで読み取り"), caption, juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(16);

        modeHeading.setBounds(area.removeFromTop(24));
        area.removeFromTop(4);
        auto modeRow = area.removeFromTop(32);
        applyButton.setBounds(modeRow.removeFromRight(120));
        modeRow.removeFromRight(8);
        modeCombo.setBounds(modeRow);

        area.removeFromTop(6);
        statusLabel.setBounds(area.removeFromTop(22));
        errorLabel.setBounds(area.removeFromTop(20));

        area.removeFromTop(10);
        auto selectedMode = modeCombo.getSelectedId();

        if (selectedMode == 2)
        {
            hostHeading.setBounds(area.removeFromTop(24));
            area.removeFromTop(6);

            auto topSplit = area.removeFromTop(250);
            qrBounds = topSplit.removeFromRight(226);
            topSplit.removeFromRight(12);

            auto ipRow = topSplit.removeFromTop(28);
            hostIpLabel.setBounds(ipRow.removeFromLeft(66));
            ipRow.removeFromLeft(4);
            refreshIpsButton.setBounds(ipRow.removeFromRight(68));
            ipRow.removeFromRight(4);
            hostIpCombo.setBounds(ipRow);

            topSplit.removeFromTop(6);
            auto portRow = topSplit.removeFromTop(28);
            hostPortLabel.setBounds(portRow.removeFromLeft(66));
            portRow.removeFromLeft(4);
            hostPortEditor.setBounds(portRow.removeFromLeft(110));

            topSplit.removeFromTop(8);
            pinEnabledToggle.setBounds(topSplit.removeFromTop(26));

            topSplit.removeFromTop(4);
            auto pinRow = topSplit.removeFromTop(28);
            pinLabel.setBounds(pinRow.removeFromLeft(66));
            pinRow.removeFromLeft(4);
            generatePinButton.setBounds(pinRow.removeFromRight(104));
            pinRow.removeFromRight(4);
            pinEditor.setBounds(pinRow);

            topSplit.removeFromTop(10);
            auto urlRow = topSplit.removeFromTop(28);
            urlLabel.setBounds(urlRow.removeFromLeft(66));
            urlRow.removeFromLeft(4);
            copyUrlButton.setBounds(urlRow.removeFromRight(76));
            urlRow.removeFromRight(4);
            urlEditor.setBounds(urlRow);

            topSplit.removeFromTop(10);
            clientsInfoLabel.setBounds(topSplit);

            area.removeFromTop(10);
            firewallHintLabel.setBounds(area.removeFromTop(64));
        }
        else if (selectedMode == 3)
        {
            qrBounds = {};
            followerHeading.setBounds(area.removeFromTop(24));
            area.removeFromTop(8);

            auto hostRow = area.removeFromTop(28);
            followerHostLabel.setBounds(hostRow.removeFromLeft(96));
            hostRow.removeFromLeft(6);
            followerHostEditor.setBounds(hostRow.removeFromLeft(240));

            area.removeFromTop(8);
            auto portRow = area.removeFromTop(28);
            followerPortLabel.setBounds(portRow.removeFromLeft(96));
            portRow.removeFromLeft(6);
            followerPortEditor.setBounds(portRow.removeFromLeft(110));

            area.removeFromTop(8);
            auto pinRow = area.removeFromTop(28);
            followerPinLabel.setBounds(pinRow.removeFromLeft(96));
            pinRow.removeFromLeft(6);
            followerPinEditor.setBounds(pinRow.removeFromLeft(180));

            area.removeFromTop(10);
            followerSyncVolumeToggle.setBounds(area.removeFromTop(28));

            area.removeFromTop(12);
            followerMetricsLabel.setBounds(area.removeFromTop(120));
        }
        else
        {
            qrBounds = {};
        }
    }

    void refreshStatus()
    {
        auto status = manager.getStatusSnapshot();

        juce::String text = utf8Text("状態: ") + status.summaryText;
        if (status.mode == NetworkSyncManager::Mode::host && status.running)
        {
            text += utf8Text("    (スマホ: ") + juce::String(status.remoteClientCount)
                  + utf8Text("台 / 子機 PC: ") + juce::String(status.followerClientCount) + utf8Text("台)");
        }
        statusLabel.setText(text, juce::dontSendNotification);

        if (status.running)
            statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xff8af7a8));
        else if (status.mode != NetworkSyncManager::Mode::off)
            statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffffd080));
        else
            statusLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);

        errorLabel.setText(status.lastError, juce::dontSendNotification);

        if (status.clients.isEmpty())
        {
            clientsInfoLabel.setText(utf8Text("接続中の端末: なし"), juce::dontSendNotification);
        }
        else
        {
            juce::StringArray lines;
            lines.add(utf8Text("接続中の端末:"));
            for (const auto& client : status.clients)
            {
                auto roleLabel = client.role == "follower" ? utf8Text("子機 PC") : utf8Text("スマホ");
                lines.add("  - [" + roleLabel + "] " + client.remoteAddress);
            }
            clientsInfoLabel.setText(lines.joinIntoString("\n"), juce::dontSendNotification);
        }

        juce::String followerText;
        if (status.mode == NetworkSyncManager::Mode::follower)
        {
            if (status.followerConnected)
            {
                followerText = utf8Text("親 PC と接続済みです。親 PC の再生・停止・フェード・割り込み操作が自動で同期されます。");
                if (status.followerRttMs >= 0)
                {
                    followerText += utf8Text("\n往復遅延 (RTT): ") + juce::String(status.followerRttMs) + " ms"
                                  + utf8Text("    時刻補正: ") + juce::String(status.followerClockOffsetMs) + " ms";
                }
            }
            else
            {
                followerText = utf8Text("親 PC への接続を待機しています。親 PC 側を「ホスト」モードにして、同じプロジェクト (.cuestage) を開いてください。");
            }
        }
        else
        {
            followerText = utf8Text("複数台の PC で同期再生するとき、サブ機側で「フォロワー」を選んで親 PC の IP アドレスを入力します。\n親 PC と同じプロジェクト (.cuestage) を開いておくと、キュー ID (または番号・名前) で自動対応します。");
        }
        followerMetricsLabel.setText(followerText, juce::dontSendNotification);
    }

private:
    static void configureHeading(juce::Label& label, const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
        label.setFont(juce::FontOptions(16.0f));
        label.setColour(juce::Label::textColourId, juce::Colours::white);
        label.setJustificationType(juce::Justification::centredLeft);
    }

    void timerCallback() override
    {
        refreshStatus();
    }

    void populateIpList(const juce::String& preferredIpToMatch = {})
    {
        auto prevIp = preferredIpToMatch.isNotEmpty() ? preferredIpToMatch : getSelectedHostIp();
        hostIpCombo.clear(juce::dontSendNotification);
        availableHostIps.clear();

        auto infos = NetworkProtocol::getLocalLanIpv4AddressInfos();
        int itemId = 1;
        int matchedId = 1;
        for (const auto& info : infos)
        {
            availableHostIps.add(info.ip);
            hostIpCombo.addItem(info.toDisplayText(), itemId);
            if (info.ip == prevIp)
                matchedId = itemId;
            ++itemId;
        }

        if (hostIpCombo.getNumItems() > 0)
            hostIpCombo.setSelectedId(matchedId, juce::dontSendNotification);
    }

    juce::String getSelectedHostIp() const
    {
        auto idx = hostIpCombo.getSelectedItemIndex();
        if (juce::isPositiveAndBelow(idx, availableHostIps.size()))
            return availableHostIps[idx];

        return availableHostIps.isEmpty() ? juce::String("127.0.0.1") : availableHostIps[0];
    }

    void loadFromManager()
    {
        auto s = manager.getSettings();
        int modeId = 1;
        if (s.mode == NetworkSyncManager::Mode::host) modeId = 2;
        else if (s.mode == NetworkSyncManager::Mode::follower) modeId = 3;
        modeCombo.setSelectedId(modeId, juce::dontSendNotification);

        populateIpList(s.preferredHostIp);

        hostPortEditor.setText(juce::String(s.hostPort), juce::dontSendNotification);
        pinEnabledToggle.setToggleState(s.pinEnabled, juce::dontSendNotification);
        pinEditor.setText(s.pinCode, juce::dontSendNotification);

        followerHostEditor.setText(s.followerHost, juce::dontSendNotification);
        followerPortEditor.setText(juce::String(s.followerPort), juce::dontSendNotification);
        followerPinEditor.setText(s.followerPin, juce::dontSendNotification);
        followerSyncVolumeToggle.setToggleState(s.followerSyncMasterVolume, juce::dontSendNotification);

        updateSectionVisibility();
        updateQrPreview();
    }

    void updateSectionVisibility()
    {
        const int modeId = modeCombo.getSelectedId();
        const bool isHost = (modeId == 2);
        const bool isFollower = (modeId == 3);

        for (auto* c : std::initializer_list<juce::Component*> {
                 &hostHeading, &hostPortLabel, &hostPortEditor, &hostIpLabel, &hostIpCombo, &refreshIpsButton,
                 &pinEnabledToggle, &pinLabel, &pinEditor, &generatePinButton,
                 &urlLabel, &urlEditor, &copyUrlButton, &clientsInfoLabel, &firewallHintLabel })
        {
            c->setVisible(isHost);
        }

        const bool pinOn = pinEnabledToggle.getToggleState();
        pinEditor.setEnabled(pinOn);
        generatePinButton.setEnabled(pinOn);

        for (auto* c : std::initializer_list<juce::Component*> {
                 &followerHeading, &followerHostLabel, &followerHostEditor,
                 &followerPortLabel, &followerPortEditor, &followerPinLabel, &followerPinEditor,
                 &followerSyncVolumeToggle, &followerMetricsLabel })
        {
            c->setVisible(isFollower);
        }

        resized();
        repaint();
    }

    void updateQrPreview()
    {
        auto ip = getSelectedHostIp();
        if (ip.isEmpty())
            ip = "127.0.0.1";

        auto port = hostPortEditor.getText().getIntValue();
        if (port < 1024 || port > 65535)
            port = 18080;

        auto url = "http://" + ip + ":" + juce::String(port) + "/";
        auto pin = pinEditor.getText().trim();
        if (pinEnabledToggle.getToggleState() && pin.isNotEmpty())
            url += "?pin=" + juce::URL::addEscapeChars(pin, true);

        urlEditor.setText(url, juce::dontSendNotification);
        qrCode.encodeText(url);
        repaint();
    }

    void applyFromControls()
    {
        auto s = manager.getSettings();
        const int modeId = modeCombo.getSelectedId();
        if (modeId == 2)      s.mode = NetworkSyncManager::Mode::host;
        else if (modeId == 3) s.mode = NetworkSyncManager::Mode::follower;
        else                  s.mode = NetworkSyncManager::Mode::off;

        auto hostPort = hostPortEditor.getText().getIntValue();
        s.hostPort = juce::jlimit(1024, 65535, hostPort > 0 ? hostPort : 18080);
        s.preferredHostIp = getSelectedHostIp();
        s.pinEnabled = pinEnabledToggle.getToggleState();
        s.pinCode = pinEditor.getText().trim();
        if (s.pinCode.isEmpty())
            s.pinCode = "1234";

        s.followerHost = followerHostEditor.getText().trim();
        auto fPort = followerPortEditor.getText().getIntValue();
        s.followerPort = juce::jlimit(1024, 65535, fPort > 0 ? fPort : 18080);
        s.followerPin = followerPinEditor.getText().trim();
        s.followerSyncMasterVolume = followerSyncVolumeToggle.getToggleState();

        manager.applySettings(s);
        updateQrPreview();
        refreshStatus();
    }

    NetworkSyncManager& manager;
    QrCodeGenerator qrCode;
    juce::Rectangle<int> qrBounds;

    juce::Label modeHeading;
    juce::ComboBox modeCombo;
    juce::TextButton applyButton;
    juce::Label statusLabel;
    juce::Label errorLabel;

    juce::Label hostHeading;
    juce::Label hostIpLabel;
    juce::ComboBox hostIpCombo;
    juce::StringArray availableHostIps;
    juce::TextButton refreshIpsButton;
    juce::Label hostPortLabel;
    juce::TextEditor hostPortEditor;
    juce::ToggleButton pinEnabledToggle;
    juce::Label pinLabel;
    juce::TextEditor pinEditor;
    juce::TextButton generatePinButton;
    juce::Label urlLabel;
    juce::TextEditor urlEditor;
    juce::TextButton copyUrlButton;
    juce::Label clientsInfoLabel;
    juce::Label firewallHintLabel;

    juce::Label followerHeading;
    juce::Label followerHostLabel;
    juce::TextEditor followerHostEditor;
    juce::Label followerPortLabel;
    juce::TextEditor followerPortEditor;
    juce::Label followerPinLabel;
    juce::TextEditor followerPinEditor;
    juce::ToggleButton followerSyncVolumeToggle;
    juce::Label followerMetricsLabel;
};

NetworkSyncDialog::NetworkSyncDialog(NetworkSyncManager& managerToUse)
    : juce::DialogWindow(utf8Text("リモート操作 / ネットワーク同期"), juce::Colour(0xff262626), true)
{
    auto content = std::make_unique<Content>(managerToUse);
    contentPtr = content.get();
    setContentOwned(content.release(), true);
    setUsingNativeTitleBar(true);
    setResizable(true, false);
    setResizeLimits(620, 560, 900, 820);
}

NetworkSyncDialog::~NetworkSyncDialog() = default;

void NetworkSyncDialog::refreshStatus()
{
    if (contentPtr != nullptr)
        contentPtr->refreshStatus();
}

void NetworkSyncDialog::closeButtonPressed()
{
    setVisible(false);
}
