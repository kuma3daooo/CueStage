#include "NetworkSyncManager.h"
#include "NetworkProtocol.h"
#include "RemoteWebUi.h"
#include "Utf8Text.h"

namespace
{
    juce::String modeToString(NetworkSyncManager::Mode mode)
    {
        switch (mode)
        {
            case NetworkSyncManager::Mode::host:     return "host";
            case NetworkSyncManager::Mode::follower: return "follower";
            case NetworkSyncManager::Mode::off:      break;
        }
        return "off";
    }

    NetworkSyncManager::Mode modeFromString(const juce::String& text)
    {
        if (text == "host")     return NetworkSyncManager::Mode::host;
        if (text == "follower") return NetworkSyncManager::Mode::follower;
        return NetworkSyncManager::Mode::off;
    }

    bool readHttpHeaderFromSocket(juce::StreamingSocket& socket,
                                  juce::String& outHeaderText,
                                  juce::MemoryBlock& outLeftover,
                                  std::function<bool()> shouldStop,
                                  int timeoutMs = 4000)
    {
        juce::MemoryBlock buffer;
        const auto deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(timeoutMs);
        char temp[2048];

        while (!shouldStop())
        {
            const auto now = juce::Time::getMillisecondCounter();
            if (static_cast<int>(deadline - now) <= 0)
                return false;

            const auto ready = socket.waitUntilReady(true, 100);
            if (ready < 0)
                return false;
            if (ready == 0)
                continue;

            const auto bytesRead = socket.read(temp, sizeof(temp), false);
            if (bytesRead <= 0)
                return false;

            buffer.append(temp, static_cast<size_t>(bytesRead));
            if (buffer.getSize() > 32768)
                return false;

            const auto* data = static_cast<const char*>(buffer.getData());
            const size_t size = buffer.getSize();
            for (size_t i = 0; i + 3 < size; ++i)
            {
                if (data[i] == '\r' && data[i + 1] == '\n' && data[i + 2] == '\r' && data[i + 3] == '\n')
                {
                    outHeaderText = juce::String::fromUTF8(data, static_cast<int>(i + 4));
                    const size_t leftoverStart = i + 4;
                    if (leftoverStart < size)
                        outLeftover.append(data + leftoverStart, size - leftoverStart);
                    return true;
                }
            }
        }

        return false;
    }
}

//==============================================================================
// ホスト側の個別クライアント接続（HTTP 応答または WebSocket セッション）

class NetworkSyncManager::HostClientSession : public juce::Thread,
                                              public std::enable_shared_from_this<HostClientSession>
{
public:
    HostClientSession(NetworkSyncManager& ownerToUse,
                      std::unique_ptr<juce::StreamingSocket> socketToUse,
                      const juce::String& clientIdToUse)
        : juce::Thread("CueStageNetClient-" + clientIdToUse),
          owner(ownerToUse),
          socket(std::move(socketToUse)),
          clientId(clientIdToUse),
          remoteAddress(socket != nullptr ? socket->getHostName() : juce::String())
    {
    }

    ~HostClientSession() override
    {
        requestClose();
        stopThread(1500);
    }

    void requestClose()
    {
        closed.store(true);
        signalThreadShouldExit();
        const juce::ScopedLock lock(sendLock);
        if (socket != nullptr)
            socket->close();
    }

    bool isWebSocketActive() const { return webSocketActive.load() && !closed.load(); }
    bool isFinished() const { return finished.load(); }
    juce::String getClientId() const { return clientId; }
    juce::String getRole() const
    {
        const juce::ScopedLock lock(metaLock);
        return role;
    }
    juce::String getRemoteAddress() const { return remoteAddress; }

    bool sendTextFrame(const juce::String& jsonText)
    {
        if (!isWebSocketActive())
            return false;

        auto frame = NetworkProtocol::encodeWebSocketTextFrame(jsonText, false);
        return sendRawFrame(frame);
    }

    bool sendRawFrame(const juce::MemoryBlock& frame)
    {
        const juce::ScopedLock lock(sendLock);
        if (closed.load() || socket == nullptr || !socket->isConnected())
            return false;

        if (!NetworkProtocol::writeAllToSocket(*socket, frame.getData(), static_cast<int>(frame.getSize())))
        {
            closed.store(true);
            socket->close();
            return false;
        }

        return true;
    }

    void run() override
    {
        struct FinishGuard
        {
            HostClientSession& self;
            ~FinishGuard()
            {
                self.webSocketActive.store(false);
                self.closed.store(true);
                self.finished.store(true);
                self.owner.refreshClientStatusList();
            }
        } guard { *this };

        if (socket == nullptr)
            return;

        juce::String headerText;
        juce::MemoryBlock rxBuffer;
        if (!readHttpHeaderFromSocket(*socket, headerText, rxBuffer, [this] { return threadShouldExit() || closed.load(); }))
            return;

        NetworkProtocol::HttpRequest req;
        if (!NetworkProtocol::parseHttpRequest(headerText, req))
            return;

        const bool isUpgrade = req.headers.getValue("upgrade", {}).equalsIgnoreCase("websocket")
                            && req.headers.getValue("sec-websocket-key", {}).isNotEmpty();

        if (!isUpgrade)
        {
            handleHttpRequest(req);
            return;
        }

        handleWebSocketSession(req, rxBuffer);
    }

private:
    void handleHttpRequest(const NetworkProtocol::HttpRequest& req)
    {
        juce::MemoryBlock response;

        if (req.method == "GET" && (req.path == "/" || req.path == "/index.html"))
        {
            response = NetworkProtocol::buildHttpResponse(
                200, "OK", "text/html; charset=utf-8", RemoteWebUi::getIndexHtml());
        }
        else if (req.method == "GET" && req.path == "/manifest.json")
        {
            response = NetworkProtocol::buildHttpResponse(
                200, "OK", "application/manifest+json; charset=utf-8", RemoteWebUi::getManifestJson());
        }
        else if (req.method == "GET" && req.path == "/health")
        {
            response = NetworkProtocol::buildHttpResponse(
                200, "OK", "application/json; charset=utf-8", "{\"ok\":true}");
        }
        else
        {
            response = NetworkProtocol::buildHttpResponse(
                404, "Not Found", "text/plain; charset=utf-8", "Not Found");
        }

        const juce::ScopedLock lock(sendLock);
        if (socket != nullptr && !closed.load())
        {
            NetworkProtocol::writeAllToSocket(*socket, response.getData(), static_cast<int>(response.getSize()));
            socket->close();
        }
    }

    void handleWebSocketSession(const NetworkProtocol::HttpRequest& req, juce::MemoryBlock& rxBuffer)
    {
        const auto currentSettings = owner.getSettings();
        const auto clientKey = req.headers.getValue("sec-websocket-key", {});
        const auto providedPin = req.queryParams.getValue("pin", {}).trim();
        const bool pinMismatch = currentSettings.pinEnabled
                              && currentSettings.pinCode.isNotEmpty()
                              && providedPin != currentSettings.pinCode;

        auto upgradeResponse = NetworkProtocol::buildWebSocketUpgradeResponse(clientKey);

        if (pinMismatch)
        {
            // 101 応答の直後に auth_failed エラーとカスタムクローズコード 4001 を返して切断する
            auto* errObj = new juce::DynamicObject();
            errObj->setProperty("type", "error");
            errObj->setProperty("code", "auth_failed");
            errObj->setProperty("message", utf8Text("PIN が一致しません。"));
            auto errFrame = NetworkProtocol::encodeWebSocketTextFrame(juce::JSON::toString(juce::var(errObj), true), false);

            const uint8_t closePayload[2] = { 0x0Fu, 0xA1u }; // 4001
            auto closeFrame = NetworkProtocol::encodeWebSocketFrame(
                NetworkProtocol::WebSocketOpcode::close, closePayload, 2, false);

            const juce::ScopedLock lock(sendLock);
            if (socket != nullptr && !closed.load())
            {
                NetworkProtocol::writeAllToSocket(*socket, upgradeResponse.getData(), static_cast<int>(upgradeResponse.getSize()));
                NetworkProtocol::writeAllToSocket(*socket, errFrame.getData(), static_cast<int>(errFrame.getSize()));
                NetworkProtocol::writeAllToSocket(*socket, closeFrame.getData(), static_cast<int>(closeFrame.getSize()));
                socket->close();
            }
            return;
        }

        {
            const juce::ScopedLock lock(metaLock);
            auto requestedRole = req.queryParams.getValue("role", "remote").toLowerCase();
            role = (requestedRole == "follower") ? "follower" : "remote";
        }

        // sendLock を保持したまま webSocketActive を立ててから 101 応答を書き込むことで、
        // クライアントが接続完了を検知した瞬間にホスト側のブロードキャスト対象へ確実に含まれ、
        // かつ 101 応答の完了後にのみ後続フレームが送信されるようにする
        {
            const juce::ScopedLock lock(sendLock);
            if (socket == nullptr || closed.load())
                return;

            webSocketActive.store(true);
            if (!NetworkProtocol::writeAllToSocket(*socket, upgradeResponse.getData(), static_cast<int>(upgradeResponse.getSize())))
            {
                webSocketActive.store(false);
                return;
            }
        }

        owner.refreshClientStatusList();

        // 接続直後に最新のスナップショットを送信
        {
            juce::String initialJson;
            {
                const juce::ScopedLock lock(owner.stateLock);
                initialJson = owner.cachedSnapshotJson;
            }
            if (initialJson.isNotEmpty())
                sendTextFrame(initialJson);
        }

        juce::MemoryBlock fragmentedMessage;
        bool inFragmentedText = false;
        char temp[4096];

        while (!threadShouldExit() && !closed.load())
        {
            while (true)
            {
                NetworkProtocol::WebSocketFrame frame;
                auto parseRes = NetworkProtocol::tryDecodeWebSocketFrame(rxBuffer, frame, true);

                if (parseRes == NetworkProtocol::FrameParseResult::incomplete)
                    break;

                if (parseRes == NetworkProtocol::FrameParseResult::protocolError)
                    return;

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::close)
                {
                    auto closeReply = NetworkProtocol::encodeWebSocketFrame(
                        NetworkProtocol::WebSocketOpcode::close, nullptr, 0, false);
                    sendRawFrame(closeReply);
                    return;
                }

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::ping)
                {
                    auto pong = NetworkProtocol::encodeWebSocketFrame(
                        NetworkProtocol::WebSocketOpcode::pong,
                        frame.payload.getData(),
                        frame.payload.getSize(),
                        false);
                    if (!sendRawFrame(pong))
                        return;
                    continue;
                }

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::pong)
                    continue;

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::text)
                {
                    fragmentedMessage.reset();
                    fragmentedMessage.append(frame.payload.getData(), frame.payload.getSize());
                    if (frame.fin)
                    {
                        auto text = juce::String::fromUTF8(
                            static_cast<const char*>(fragmentedMessage.getData()),
                            static_cast<int>(fragmentedMessage.getSize()));
                        handleIncomingJson(text);
                        fragmentedMessage.reset();
                        inFragmentedText = false;
                    }
                    else
                    {
                        inFragmentedText = true;
                    }
                }
                else if (frame.opcode == NetworkProtocol::WebSocketOpcode::continuation && inFragmentedText)
                {
                    fragmentedMessage.append(frame.payload.getData(), frame.payload.getSize());
                    if (fragmentedMessage.getSize() > 2 * 1024 * 1024)
                        return;

                    if (frame.fin)
                    {
                        auto text = juce::String::fromUTF8(
                            static_cast<const char*>(fragmentedMessage.getData()),
                            static_cast<int>(fragmentedMessage.getSize()));
                        handleIncomingJson(text);
                        fragmentedMessage.reset();
                        inFragmentedText = false;
                    }
                }
            }

            if (socket == nullptr || !socket->isConnected())
                return;

            const auto ready = socket->waitUntilReady(true, 150);
            if (ready < 0)
                return;
            if (ready == 0)
                continue;

            const auto bytesRead = socket->read(temp, sizeof(temp), false);
            if (bytesRead <= 0)
                return;

            rxBuffer.append(temp, static_cast<size_t>(bytesRead));
        }
    }

    void handleIncomingJson(const juce::String& jsonText)
    {
        auto parsed = juce::JSON::parse(jsonText);
        if (!parsed.isObject())
            return;

        auto type = parsed.getProperty("type", {}).toString();

        if (type == "ping_time")
        {
            auto* reply = new juce::DynamicObject();
            reply->setProperty("type", "pong_time");
            reply->setProperty("clientSendMs", parsed.getProperty("clientSendMs", 0));
            reply->setProperty("serverTimeMs", juce::Time::currentTimeMillis());
            sendTextFrame(juce::JSON::toString(juce::var(reply), true));
            return;
        }

        if (type == "command")
        {
            RemoteCommand cmd;
            cmd.action = parsed.getProperty("action", {}).toString().trim();
            cmd.cueId = parsed.getProperty("cueId", {}).toString();
            cmd.requestId = parsed.getProperty("requestId", {}).toString();
            cmd.clientId = clientId;

            auto valueVar = parsed.getProperty("value", juce::var());
            if (valueVar.isBool())
                cmd.boolValue = static_cast<bool>(valueVar);
            else if (valueVar.isDouble() || valueVar.isInt() || valueVar.isInt64())
                cmd.doubleValue = static_cast<double>(valueVar);

            if (cmd.action.isEmpty())
                return;

            if (owner.isDuplicateRequestId(cmd.requestId))
                return;

            owner.dispatchRemoteCommandAsync(std::move(cmd));
        }
    }

    NetworkSyncManager& owner;
    std::unique_ptr<juce::StreamingSocket> socket;
    juce::String clientId;
    juce::String remoteAddress;

    mutable juce::CriticalSection metaLock;
    juce::String role = "remote";

    juce::CriticalSection sendLock;
    std::atomic<bool> webSocketActive { false };
    std::atomic<bool> closed { false };
    std::atomic<bool> finished { false };
};

//==============================================================================
// ホスト側リスナースレッド

class NetworkSyncManager::HostServerThread : public juce::Thread
{
public:
    HostServerThread(NetworkSyncManager& ownerToUse, int portToUse)
        : juce::Thread("CueStageNetHost"),
          owner(ownerToUse),
          port(portToUse)
    {
    }

    ~HostServerThread() override
    {
        requestStop();
        stopThread(2000);
    }

    void requestStop()
    {
        signalThreadShouldExit();
        const juce::ScopedLock lock(listenerLock);
        listenerSocket.close();
    }

    void run() override
    {
        {
            const juce::ScopedLock lock(listenerLock);
            if (!listenerSocket.createListener(port, {}))
            {
                owner.hostListening.store(false);
                owner.updateStatusError(
                    utf8Text("ポート ") + juce::String(port)
                    + utf8Text(" を開けませんでした。他のアプリが使用中か確認してください。"));
                return;
            }
        }

        owner.hostListening.store(true);
        owner.updateStatusError({});
        owner.notifyStatusChangedAsync();

        int nextClientNumber = 1;

        while (!threadShouldExit())
        {
            pruneFinishedClients();

            int ready = 0;
            {
                const juce::ScopedLock lock(listenerLock);
                ready = listenerSocket.waitUntilReady(true, 150);
            }

            if (ready < 0)
                break;

            if (ready == 0)
                continue;

            std::unique_ptr<juce::StreamingSocket> clientSocket;
            {
                const juce::ScopedLock lock(listenerLock);
                if (threadShouldExit())
                    break;
                clientSocket.reset(listenerSocket.waitForNextConnection());
            }

            if (clientSocket == nullptr)
                continue;

            auto session = std::make_shared<HostClientSession>(
                owner,
                std::move(clientSocket),
                "c" + juce::String(nextClientNumber++));

            {
                const juce::ScopedLock lock(owner.clientsLock);
                owner.hostClients.push_back(session);
            }

            session->startThread();
        }

        {
            const juce::ScopedLock lock(listenerLock);
            listenerSocket.close();
        }

        owner.hostListening.store(false);
        owner.notifyStatusChangedAsync();
    }

private:
    void pruneFinishedClients()
    {
        std::vector<std::shared_ptr<HostClientSession>> dead;
        {
            const juce::ScopedLock lock(owner.clientsLock);
            for (auto it = owner.hostClients.begin(); it != owner.hostClients.end();)
            {
                if ((*it)->isFinished())
                {
                    dead.push_back(*it);
                    it = owner.hostClients.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }
        // ロック外でスレッド終了を回収する
        dead.clear();
    }

    NetworkSyncManager& owner;
    int port = 18080;
    juce::CriticalSection listenerLock;
    juce::StreamingSocket listenerSocket;
};

//==============================================================================
// フォロワー PC 用 WebSocket クライアントスレッド

class NetworkSyncManager::FollowerClientThread : public juce::Thread
{
public:
    FollowerClientThread(NetworkSyncManager& ownerToUse,
                         const juce::String& hostToUse,
                         int portToUse,
                         const juce::String& pinToUse)
        : juce::Thread("CueStageNetFollower"),
          owner(ownerToUse),
          host(hostToUse.trim()),
          port(portToUse),
          pin(pinToUse.trim())
    {
    }

    ~FollowerClientThread() override
    {
        requestStop();
        stopThread(2000);
    }

    void requestStop()
    {
        signalThreadShouldExit();
        const juce::ScopedLock lock(socketLock);
        if (activeSocket != nullptr)
            activeSocket->close();
    }

    void run() override
    {
        while (!threadShouldExit())
        {
            runSingleConnection();

            owner.followerConnectedFlag.store(false);
            owner.followerRttMs.store(-1);
            owner.notifyStatusChangedAsync();

            for (int step = 0; step < 20 && !threadShouldExit(); ++step)
                wait(100);
        }
    }

private:
    bool sendMaskedText(juce::StreamingSocket& socket, const juce::String& text)
    {
        auto frame = NetworkProtocol::encodeWebSocketTextFrame(text, true);
        const juce::ScopedLock lock(socketLock);
        if (threadShouldExit() || !socket.isConnected())
            return false;

        return NetworkProtocol::writeAllToSocket(socket, frame.getData(), static_cast<int>(frame.getSize()));
    }

    void sendTimePing(juce::StreamingSocket& socket)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("type", "ping_time");
        obj->setProperty("clientSendMs", juce::Time::currentTimeMillis());
        sendMaskedText(socket, juce::JSON::toString(juce::var(obj), true));
    }

    void runSingleConnection()
    {
        if (host.isEmpty() || port <= 0)
        {
            owner.updateStatusError(utf8Text("接続先ホストまたはポートが未設定です。"));
            return;
        }

        auto socket = std::make_unique<juce::StreamingSocket>();
        if (!socket->connect(host, port, 3000))
        {
            owner.updateStatusError(
                utf8Text("親 PC (") + host + ":" + juce::String(port) + utf8Text(") へ接続できません。再試行中..."));
            return;
        }

        {
            const juce::ScopedLock lock(socketLock);
            activeSocket = socket.get();
        }

        struct ActiveReset
        {
            FollowerClientThread& self;
            ~ActiveReset()
            {
                const juce::ScopedLock lock(self.socketLock);
                self.activeSocket = nullptr;
            }
        } activeReset { *this };

        const auto clientKey = NetworkProtocol::generateWebSocketClientKey();
        auto target = juce::String("/ws?role=follower");
        if (pin.isNotEmpty())
            target += "&pin=" + juce::URL::addEscapeChars(pin, true);

        auto handshake = NetworkProtocol::buildWebSocketClientHandshake(
            host + ":" + juce::String(port), target, clientKey);

        if (!NetworkProtocol::writeAllToSocket(*socket, handshake.getData(), static_cast<int>(handshake.getSize())))
        {
            owner.updateStatusError(utf8Text("ハンドシェイク送信に失敗しました。"));
            return;
        }

        juce::String responseHeader;
        juce::MemoryBlock rxBuffer;
        if (!readHttpHeaderFromSocket(*socket, responseHeader, rxBuffer, [this] { return threadShouldExit(); }))
        {
            owner.updateStatusError(utf8Text("親 PC からの応答がタイムアウトしました。"));
            return;
        }

        if (!NetworkProtocol::verifyWebSocketServerHandshake(responseHeader, clientKey))
        {
            owner.updateStatusError(utf8Text("親 PC との WebSocket ハンドシェイクに失敗しました。"));
            return;
        }

        owner.followerConnectedFlag.store(true);
        owner.updateStatusError({});
        owner.notifyStatusChangedAsync();

        sendTimePing(*socket);
        auto lastPingMs = juce::Time::currentTimeMillis();

        juce::MemoryBlock fragmentedMessage;
        bool inFragmentedText = false;
        char temp[4096];

        while (!threadShouldExit() && socket->isConnected())
        {
            const auto nowMs = juce::Time::currentTimeMillis();
            if (nowMs - lastPingMs >= 5000)
            {
                sendTimePing(*socket);
                lastPingMs = nowMs;
            }

            while (true)
            {
                NetworkProtocol::WebSocketFrame frame;
                auto parseRes = NetworkProtocol::tryDecodeWebSocketFrame(rxBuffer, frame, false);

                if (parseRes == NetworkProtocol::FrameParseResult::incomplete)
                    break;

                if (parseRes == NetworkProtocol::FrameParseResult::protocolError)
                    return;

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::close)
                    return;

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::ping)
                {
                    auto pong = NetworkProtocol::encodeWebSocketFrame(
                        NetworkProtocol::WebSocketOpcode::pong,
                        frame.payload.getData(),
                        frame.payload.getSize(),
                        true);
                    const juce::ScopedLock lock(socketLock);
                    if (!NetworkProtocol::writeAllToSocket(*socket, pong.getData(), static_cast<int>(pong.getSize())))
                        return;
                    continue;
                }

                if (frame.opcode == NetworkProtocol::WebSocketOpcode::text)
                {
                    fragmentedMessage.reset();
                    fragmentedMessage.append(frame.payload.getData(), frame.payload.getSize());
                    if (frame.fin)
                    {
                        auto text = juce::String::fromUTF8(
                            static_cast<const char*>(fragmentedMessage.getData()),
                            static_cast<int>(fragmentedMessage.getSize()));
                        handleHostMessage(text);
                        fragmentedMessage.reset();
                        inFragmentedText = false;
                    }
                    else
                    {
                        inFragmentedText = true;
                    }
                }
                else if (frame.opcode == NetworkProtocol::WebSocketOpcode::continuation && inFragmentedText)
                {
                    fragmentedMessage.append(frame.payload.getData(), frame.payload.getSize());
                    if (fragmentedMessage.getSize() > 2 * 1024 * 1024)
                        return;

                    if (frame.fin)
                    {
                        auto text = juce::String::fromUTF8(
                            static_cast<const char*>(fragmentedMessage.getData()),
                            static_cast<int>(fragmentedMessage.getSize()));
                        handleHostMessage(text);
                        fragmentedMessage.reset();
                        inFragmentedText = false;
                    }
                }
            }

            const auto ready = socket->waitUntilReady(true, 100);
            if (ready < 0)
                return;
            if (ready == 0)
                continue;

            const auto bytesRead = socket->read(temp, sizeof(temp), false);
            if (bytesRead <= 0)
                return;

            rxBuffer.append(temp, static_cast<size_t>(bytesRead));
        }
    }

    void handleHostMessage(const juce::String& jsonText)
    {
        auto parsed = juce::JSON::parse(jsonText);
        if (!parsed.isObject())
            return;

        auto type = parsed.getProperty("type", {}).toString();

        if (type == "error")
        {
            auto code = parsed.getProperty("code", {}).toString();
            auto msg = parsed.getProperty("message", {}).toString();
            if (code == "auth_failed")
                owner.updateStatusError(utf8Text("PIN 認証に失敗しました。親 PC の PIN を確認してください。"));
            else if (msg.isNotEmpty())
                owner.updateStatusError(msg);
            return;
        }

        if (type == "pong_time")
        {
            const auto t1 = juce::Time::currentTimeMillis();
            const auto t0 = static_cast<juce::int64>(parsed.getProperty("clientSendMs", 0));
            const auto serverMs = static_cast<juce::int64>(parsed.getProperty("serverTimeMs", 0));
            const auto rtt = juce::jmax<juce::int64>(0, t1 - t0);
            const auto estimatedServerNow = serverMs + rtt / 2;
            const auto offset = estimatedServerNow - t1;

            owner.followerRttMs.store(static_cast<int>(rtt));
            owner.followerClockOffsetMs.store(offset);
            owner.notifyStatusChangedAsync();
            return;
        }

        if (type == "sync_event")
        {
            SyncEvent ev;
            ev.action = parsed.getProperty("action", {}).toString();
            ev.cueId = parsed.getProperty("cueId", {}).toString();
            ev.cueNumber = parsed.getProperty("cueNumber", {}).toString();
            ev.cueName = parsed.getProperty("cueName", {}).toString();
            ev.startPositionSeconds = static_cast<double>(parsed.getProperty("startPositionSeconds", 0.0));
            ev.fadeSeconds = static_cast<double>(parsed.getProperty("fadeSeconds", -1.0));
            ev.boolValue = static_cast<bool>(parsed.getProperty("boolValue", false));
            ev.doubleValue = static_cast<double>(parsed.getProperty("doubleValue", 0.0));
            ev.executeAtServerTimeMs = static_cast<juce::int64>(parsed.getProperty("executeAtServerTimeMs", 0));

            if (ev.executeAtServerTimeMs > 0)
            {
                const auto estimatedServerNow = juce::Time::currentTimeMillis() + owner.followerClockOffsetMs.load();
                ev.localDelayMs = juce::jlimit<juce::int64>(0, 500, ev.executeAtServerTimeMs - estimatedServerNow);
            }

            if (ev.action.isNotEmpty())
                owner.dispatchFollowerSyncEventAsync(std::move(ev));
        }
    }

    NetworkSyncManager& owner;
    juce::String host;
    int port = 18080;
    juce::String pin;

    juce::CriticalSection socketLock;
    juce::StreamingSocket* activeSocket = nullptr;
};

//==============================================================================
// NetworkSyncManager 本体

NetworkSyncManager::NetworkSyncManager()
    : aliveFlag(std::make_shared<std::atomic<bool>>(true))
{
}

NetworkSyncManager::~NetworkSyncManager()
{
    aliveFlag->store(false);
    stop();
}

juce::File NetworkSyncManager::getSettingsFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("CueStage")
        .getChildFile("networkSync.json");
}

juce::String NetworkSyncManager::generateRandomPin()
{
    auto value = juce::Random::getSystemRandom().nextInt(10000);
    return juce::String(value).paddedLeft('0', 4);
}

void NetworkSyncManager::loadSettings()
{
    auto file = getSettingsFile();
    if (!file.existsAsFile())
        return;

    auto parsed = juce::JSON::parse(file);
    if (!parsed.isObject())
        return;

    Settings loaded;
    loaded.mode = modeFromString(parsed.getProperty("mode", "off").toString());
    loaded.hostPort = juce::jlimit(1024, 65535, static_cast<int>(parsed.getProperty("hostPort", 18080)));
    loaded.pinEnabled = static_cast<bool>(parsed.getProperty("pinEnabled", false));
    loaded.pinCode = parsed.getProperty("pinCode", "1234").toString().trim();
    if (loaded.pinCode.isEmpty())
        loaded.pinCode = "1234";
    loaded.preferredHostIp = parsed.getProperty("preferredHostIp", {}).toString().trim();
    loaded.followerHost = parsed.getProperty("followerHost", "127.0.0.1").toString().trim();
    loaded.followerPort = juce::jlimit(1024, 65535, static_cast<int>(parsed.getProperty("followerPort", 18080)));
    loaded.followerPin = parsed.getProperty("followerPin", {}).toString().trim();
    loaded.followerSyncMasterVolume = static_cast<bool>(parsed.getProperty("followerSyncMasterVolume", false));
    loaded.syncLeadTimeMs = juce::jlimit(0, 300, static_cast<int>(parsed.getProperty("syncLeadTimeMs", 0)));

    applySettings(loaded);
}

void NetworkSyncManager::saveSettings() const
{
    auto current = getSettings();
    auto* obj = new juce::DynamicObject();
    obj->setProperty("mode", modeToString(current.mode));
    obj->setProperty("hostPort", current.hostPort);
    obj->setProperty("pinEnabled", current.pinEnabled);
    obj->setProperty("pinCode", current.pinCode);
    obj->setProperty("preferredHostIp", current.preferredHostIp);
    obj->setProperty("followerHost", current.followerHost);
    obj->setProperty("followerPort", current.followerPort);
    obj->setProperty("followerPin", current.followerPin);
    obj->setProperty("followerSyncMasterVolume", current.followerSyncMasterVolume);
    obj->setProperty("syncLeadTimeMs", current.syncLeadTimeMs);

    auto file = getSettingsFile();
    file.getParentDirectory().createDirectory();
    if (!file.replaceWithText(juce::JSON::toString(juce::var(obj), false)))
    {
        juce::Logger::writeToLog(
            utf8Text("NetworkSyncManager::saveSettings: 設定の保存に失敗しました。filePath=")
            + file.getFullPathName());
    }
}

NetworkSyncManager::Settings NetworkSyncManager::getSettings() const
{
    const juce::ScopedLock lock(stateLock);
    return settings;
}

void NetworkSyncManager::stop()
{
    if (hostThread != nullptr)
    {
        hostThread->requestStop();
        hostThread.reset();
    }

    {
        std::vector<std::shared_ptr<HostClientSession>> clientsCopy;
        {
            const juce::ScopedLock lock(clientsLock);
            clientsCopy.swap(hostClients);
            cachedClientsSnapshot.clear();
        }
        for (auto& client : clientsCopy)
            client->requestClose();
        clientsCopy.clear();
    }

    if (followerThread != nullptr)
    {
        followerThread->requestStop();
        followerThread.reset();
    }

    hostListening.store(false);
    followerConnectedFlag.store(false);
    followerRttMs.store(-1);
    followerClockOffsetMs.store(0);
}

void NetworkSyncManager::applySettings(const Settings& newSettings)
{
    stop();

    {
        const juce::ScopedLock lock(stateLock);
        settings = newSettings;
        settings.hostPort = juce::jlimit(1024, 65535, settings.hostPort);
        settings.followerPort = juce::jlimit(1024, 65535, settings.followerPort);
        settings.syncLeadTimeMs = juce::jlimit(0, 300, settings.syncLeadTimeMs);
        lastErrorMessage.clear();
    }

    auto sanitized = getSettings();

    if (sanitized.mode == Mode::host)
    {
        hostThread = std::make_unique<HostServerThread>(*this, sanitized.hostPort);
        hostThread->startThread();
    }
    else if (sanitized.mode == Mode::follower)
    {
        followerThread = std::make_unique<FollowerClientThread>(
            *this, sanitized.followerHost, sanitized.followerPort, sanitized.followerPin);
        followerThread->startThread();
    }

    saveSettings();
    notifyStatusChangedAsync();
}

NetworkSyncManager::Mode NetworkSyncManager::getMode() const
{
    const juce::ScopedLock lock(stateLock);
    return settings.mode;
}

bool NetworkSyncManager::isHostRunning() const
{
    return hostListening.load();
}

bool NetworkSyncManager::isFollowerConnected() const
{
    return followerConnectedFlag.load();
}

int NetworkSyncManager::getTotalConnectedClients() const
{
    const juce::ScopedLock lock(clientsLock);
    return cachedClientsSnapshot.size();
}

NetworkSyncManager::StatusSnapshot NetworkSyncManager::getStatusSnapshot() const
{
    StatusSnapshot status;
    {
        const juce::ScopedLock lock(stateLock);
        status.mode = settings.mode;
        status.lastError = lastErrorMessage;
    }

    {
        const juce::ScopedLock lock(clientsLock);
        status.clients = cachedClientsSnapshot;
    }

    for (const auto& client : status.clients)
    {
        if (client.role == "follower")
            ++status.followerClientCount;
        else
            ++status.remoteClientCount;
    }

    status.followerConnected = followerConnectedFlag.load();
    status.followerRttMs = followerRttMs.load();
    status.followerClockOffsetMs = followerClockOffsetMs.load();

    if (status.mode == Mode::host)
    {
        status.running = hostListening.load();
        if (status.running)
        {
            const auto total = status.remoteClientCount + status.followerClientCount;
            status.summaryText = total > 0
                ? utf8Text("ホスト (") + juce::String(total) + utf8Text("台)")
                : utf8Text("ホスト待機中");
        }
        else
        {
            status.summaryText = utf8Text("ホスト停止");
        }
    }
    else if (status.mode == Mode::follower)
    {
        status.running = status.followerConnected;
        status.summaryText = status.followerConnected
            ? utf8Text("子機: 同期中")
            : utf8Text("子機: 接続待機");
    }
    else
    {
        status.running = false;
        status.summaryText = utf8Text("リモート: OFF");
    }

    return status;
}

juce::String NetworkSyncManager::buildHostAccessUrl(const juce::String& overrideIp, bool includePin) const
{
    auto current = getSettings();
    auto activeIps = NetworkProtocol::getLocalLanIpv4Addresses();
    auto ip = overrideIp.trim();

    if (ip.isEmpty() && current.preferredHostIp.isNotEmpty() && activeIps.contains(current.preferredHostIp))
        ip = current.preferredHostIp.trim();

    if (ip.isEmpty())
        ip = activeIps.isEmpty() ? juce::String("127.0.0.1") : activeIps[0];

    auto url = "http://" + ip + ":" + juce::String(current.hostPort) + "/";
    if (includePin && current.pinEnabled && current.pinCode.isNotEmpty())
        url += "?pin=" + juce::URL::addEscapeChars(current.pinCode, true);

    return url;
}

void NetworkSyncManager::publishStateSnapshot(const juce::var& snapshotObject)
{
    auto json = juce::JSON::toString(snapshotObject, true);
    {
        const juce::ScopedLock lock(stateLock);
        cachedSnapshotJson = json;
    }

    if (!hostListening.load())
        return;

    std::vector<std::shared_ptr<HostClientSession>> clientsCopy;
    {
        const juce::ScopedLock lock(clientsLock);
        clientsCopy = hostClients;
    }

    for (auto& client : clientsCopy)
    {
        if (client->isWebSocketActive())
            client->sendTextFrame(json);
    }
}

void NetworkSyncManager::publishPlaybackTick(const juce::var& tickObject)
{
    if (!hostListening.load())
        return;

    std::vector<std::shared_ptr<HostClientSession>> clientsCopy;
    {
        const juce::ScopedLock lock(clientsLock);
        clientsCopy = hostClients;
    }

    if (clientsCopy.empty())
        return;

    auto json = juce::JSON::toString(tickObject, true);
    for (auto& client : clientsCopy)
    {
        if (client->isWebSocketActive() && client->getRole() == "remote")
            client->sendTextFrame(json);
    }
}

void NetworkSyncManager::sendErrorToClient(const juce::String& clientId,
                                           const juce::String& message,
                                           const juce::String& code)
{
    if (!hostListening.load())
        return;

    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "error");
    obj->setProperty("code", code);
    obj->setProperty("message", message);
    auto json = juce::JSON::toString(juce::var(obj), true);

    std::vector<std::shared_ptr<HostClientSession>> clientsCopy;
    {
        const juce::ScopedLock lock(clientsLock);
        clientsCopy = hostClients;
    }

    for (auto& client : clientsCopy)
    {
        if (client->isWebSocketActive() && (clientId.isEmpty() || client->getClientId() == clientId))
            client->sendTextFrame(json);
    }
}

void NetworkSyncManager::broadcastSyncEvent(const SyncEvent& event)
{
    if (!hostListening.load())
        return;

    std::vector<std::shared_ptr<HostClientSession>> followers;
    {
        const juce::ScopedLock lock(clientsLock);
        for (auto& client : hostClients)
            if (client->isWebSocketActive() && client->getRole() == "follower")
                followers.push_back(client);
    }

    if (followers.empty())
        return;

    const auto leadMs = getSettings().syncLeadTimeMs;
    const auto executeAt = event.executeAtServerTimeMs > 0
        ? event.executeAtServerTimeMs
        : (leadMs > 0 ? (juce::Time::currentTimeMillis() + leadMs) : 0);

    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "sync_event");
    obj->setProperty("action", event.action);
    obj->setProperty("cueId", event.cueId);
    obj->setProperty("cueNumber", event.cueNumber);
    obj->setProperty("cueName", event.cueName);
    obj->setProperty("startPositionSeconds", event.startPositionSeconds);
    obj->setProperty("fadeSeconds", event.fadeSeconds);
    obj->setProperty("boolValue", event.boolValue);
    obj->setProperty("doubleValue", event.doubleValue);
    obj->setProperty("executeAtServerTimeMs", executeAt);

    auto json = juce::JSON::toString(juce::var(obj), true);
    for (auto& follower : followers)
        follower->sendTextFrame(json);
}

void NetworkSyncManager::notifyStatusChangedAsync()
{
    auto alive = aliveFlag;
    juce::MessageManager::callAsync([this, alive]
    {
        if (!alive->load())
            return;

        if (onStatusChanged != nullptr)
            onStatusChanged();
    });
}

void NetworkSyncManager::dispatchRemoteCommandAsync(RemoteCommand command)
{
    auto alive = aliveFlag;
    juce::MessageManager::callAsync([this, alive, cmd = std::move(command)]
    {
        if (!alive->load())
            return;

        if (onRemoteCommand != nullptr)
            onRemoteCommand(cmd);
    });
}

void NetworkSyncManager::dispatchFollowerSyncEventAsync(SyncEvent event)
{
    auto alive = aliveFlag;
    juce::MessageManager::callAsync([this, alive, ev = std::move(event)]
    {
        if (!alive->load())
            return;

        if (onFollowerSyncEvent != nullptr)
            onFollowerSyncEvent(ev);
    });
}

bool NetworkSyncManager::isDuplicateRequestId(const juce::String& requestId)
{
    if (requestId.isEmpty())
        return false;

    const juce::ScopedLock lock(dedupLock);
    if (recentRequestIds.contains(requestId))
        return true;

    recentRequestIds.add(requestId);
    while (recentRequestIds.size() > 64)
        recentRequestIds.remove(0);

    return false;
}

void NetworkSyncManager::updateStatusError(const juce::String& errorText)
{
    {
        const juce::ScopedLock lock(stateLock);
        lastErrorMessage = errorText;
    }
    notifyStatusChangedAsync();
}

void NetworkSyncManager::refreshClientStatusList()
{
    juce::Array<ConnectedClientInfo> nextList;
    {
        const juce::ScopedLock lock(clientsLock);
        for (const auto& client : hostClients)
        {
            if (!client->isWebSocketActive())
                continue;

            ConnectedClientInfo info;
            info.clientId = client->getClientId();
            info.role = client->getRole();
            info.remoteAddress = client->getRemoteAddress();
            nextList.add(info);
        }
        cachedClientsSnapshot = nextList;
    }

    notifyStatusChangedAsync();
}
