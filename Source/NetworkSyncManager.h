#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

// ローカル LAN 上でのスマホリモート操作（内蔵 HTTP + WebSocket サーバー）と、
// 複数 PC 間での CueStage 同期（ホスト / フォロワー）を統括するマネージャー。
// すべてのネットワーク I/O は専用バックグラウンドスレッドで実行し、
// コマンドおよび同期イベントは必ず JUCE メッセージスレッドへ安全にディスパッチする。
class NetworkSyncManager
{
public:
    enum class Mode
    {
        off = 0,
        host = 1,
        follower = 2
    };

    struct Settings
    {
        Mode mode = Mode::off;
        int hostPort = 18080;
        bool pinEnabled = false;
        juce::String pinCode = "1234";
        juce::String preferredHostIp;
        juce::String followerHost = "127.0.0.1";
        int followerPort = 18080;
        juce::String followerPin;
        bool followerSyncMasterVolume = false;
        int syncLeadTimeMs = 0;
    };

    struct RemoteCommand
    {
        juce::String action;
        juce::String cueId;
        bool boolValue = false;
        double doubleValue = 0.0;
        juce::String requestId;
        juce::String clientId;
    };

    struct SyncEvent
    {
        juce::String action;
        juce::String cueId;
        juce::String cueNumber;
        juce::String cueName;
        double startPositionSeconds = 0.0;
        double fadeSeconds = -1.0;
        bool boolValue = false;
        double doubleValue = 0.0;
        juce::int64 executeAtServerTimeMs = 0;
        juce::int64 localDelayMs = 0;
    };

    struct ConnectedClientInfo
    {
        juce::String clientId;
        juce::String role; // "remote" or "follower"
        juce::String remoteAddress;
    };

    struct StatusSnapshot
    {
        Mode mode = Mode::off;
        bool running = false;
        bool followerConnected = false;
        int remoteClientCount = 0;
        int followerClientCount = 0;
        int followerRttMs = -1;
        juce::int64 followerClockOffsetMs = 0;
        juce::String summaryText;
        juce::String lastError;
        juce::Array<ConnectedClientInfo> clients;
    };

    NetworkSyncManager();
    ~NetworkSyncManager();

    void loadSettings();
    void saveSettings() const;

    Settings getSettings() const;
    void applySettings(const Settings& newSettings);
    void stop();

    Mode getMode() const;
    bool isHostRunning() const;
    bool isFollowerConnected() const;
    int getTotalConnectedClients() const;
    StatusSnapshot getStatusSnapshot() const;

    // 現在のホスト URL（QR コードおよびコピー用）
    juce::String buildHostAccessUrl(const juce::String& overrideIp = {}, bool includePin = true) const;

    // ホスト側から接続中クライアントへ状態スナップショットを配信する
    void publishStateSnapshot(const juce::var& snapshotObject);

    // ホスト側から再生経過時間の軽量 tick を配信する
    void publishPlaybackTick(const juce::var& tickObject);

    // ホスト側から特定クライアントまたは全員へエラー通知を送る
    void sendErrorToClient(const juce::String& clientId, const juce::String& message, const juce::String& code = "command_error");

    // ホスト側から全フォロワー PC へ同期イベントを送信する
    void broadcastSyncEvent(const SyncEvent& event);

    // メッセージスレッド上で呼ばれるコールバック
    std::function<void(const RemoteCommand&)> onRemoteCommand;
    std::function<void(const SyncEvent&)> onFollowerSyncEvent;
    std::function<void()> onStatusChanged;

    static juce::File getSettingsFile();
    static juce::String generateRandomPin();

private:
    class HostClientSession;
    class HostServerThread;
    class FollowerClientThread;

    void notifyStatusChangedAsync();
    void dispatchRemoteCommandAsync(RemoteCommand command);
    void dispatchFollowerSyncEventAsync(SyncEvent event);
    bool isDuplicateRequestId(const juce::String& requestId);
    void updateStatusError(const juce::String& errorText);
    void refreshClientStatusList();

    mutable juce::CriticalSection stateLock;
    Settings settings;
    juce::String cachedSnapshotJson;
    juce::String lastErrorMessage;
    std::atomic<bool> hostListening { false };
    std::atomic<bool> followerConnectedFlag { false };
    std::atomic<int> followerRttMs { -1 };
    std::atomic<juce::int64> followerClockOffsetMs { 0 };

    mutable juce::CriticalSection clientsLock;
    std::vector<std::shared_ptr<HostClientSession>> hostClients;
    juce::Array<ConnectedClientInfo> cachedClientsSnapshot;

    juce::CriticalSection dedupLock;
    juce::StringArray recentRequestIds;

    std::unique_ptr<HostServerThread> hostThread;
    std::unique_ptr<FollowerClientThread> followerThread;
    std::shared_ptr<std::atomic<bool>> aliveFlag;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NetworkSyncManager)
};
