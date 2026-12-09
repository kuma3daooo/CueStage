#pragma once

#include <JuceHeader.h>
#include <array>
#include <cstdint>

// ローカルネットワーク同期およびスマホ操作向けの HTTP / WebSocket (RFC 6455) プロトコル補助。
// 外部ライブラリに依存せず、JUCE の StreamingSocket 上で安全に動作する。
namespace NetworkProtocol
{
    struct HttpRequest
    {
        juce::String method;
        juce::String rawTarget;
        juce::String path;
        juce::StringPairArray queryParams;
        juce::StringPairArray headers; // ヘッダ名はすべて小文字に正規化
    };

    enum class WebSocketOpcode : uint8_t
    {
        continuation = 0x0,
        text = 0x1,
        binary = 0x2,
        close = 0x8,
        ping = 0x9,
        pong = 0xA
    };

    struct WebSocketFrame
    {
        bool fin = true;
        WebSocketOpcode opcode = WebSocketOpcode::text;
        juce::MemoryBlock payload;
    };

    enum class FrameParseResult
    {
        incomplete,
        frameReady,
        protocolError
    };

    // RFC 3174 SHA-1 (20バイト)
    std::array<uint8_t, 20> computeSha1(const void* data, size_t sizeBytes);

    // RFC 6455 Sec-WebSocket-Accept 値を計算する
    juce::String computeWebSocketAcceptKey(const juce::String& clientKey);

    // クライアントハンドシェイク用のランダムな Sec-WebSocket-Key を生成する
    juce::String generateWebSocketClientKey();

    // URL のクエリ値を簡易デコードする
    juce::String urlDecode(const juce::String& encoded);

    // HTTP リクエストヘッダ部 (\r\n\r\n まで) をパースする
    bool parseHttpRequest(const juce::String& headerText, HttpRequest& outRequest);

    // HTTP レスポンスを構築する
    juce::MemoryBlock buildHttpResponse(int statusCode,
                                        const juce::String& statusReason,
                                        const juce::String& contentType,
                                        const juce::String& bodyUtf8,
                                        const juce::StringPairArray& extraHeaders = {});

    // WebSocket ハンドシェイク応答 (101 Switching Protocols) を構築する
    juce::MemoryBlock buildWebSocketUpgradeResponse(const juce::String& clientKey);

    // クライアント側 WebSocket ハンドシェイク要求を構築する
    juce::MemoryBlock buildWebSocketClientHandshake(const juce::String& hostHeader,
                                                    const juce::String& targetPathWithQuery,
                                                    const juce::String& clientKey);

    // サーバーからの 101 応答を検証する
    bool verifyWebSocketServerHandshake(const juce::String& responseHeaderText,
                                        const juce::String& expectedClientKey);

    // WebSocket フレームをエンコードする (サーバー送信時は masked=false、クライアント送信時は masked=true)
    juce::MemoryBlock encodeWebSocketFrame(WebSocketOpcode opcode,
                                           const void* payloadData,
                                           size_t payloadSize,
                                           bool masked);
    juce::MemoryBlock encodeWebSocketTextFrame(const juce::String& textUtf8, bool masked);

    // 受信バッファから 1 フレームを取り出す。成功時は消費済みバイトを buffer から削除する。
    FrameParseResult tryDecodeWebSocketFrame(juce::MemoryBlock& buffer,
                                             WebSocketFrame& outFrame,
                                             bool requireMasked,
                                             size_t maxPayloadBytes = 2 * 1024 * 1024);

    // ソケットへ確実に全バイト書き込む (切断時は false)
    bool writeAllToSocket(juce::StreamingSocket& socket, const void* data, int numBytes);

    struct LanAddressInfo
    {
        juce::String ip;
        juce::String adapterName;
        bool hasDefaultGateway = false;
        bool isVirtualOrTunnel = false;

        juce::String toDisplayText() const
        {
            return adapterName.isNotEmpty() ? (ip + " (" + adapterName + ")") : ip;
        }
    };

    // ローカル LAN で現在通信可能 (Up) な IPv4 アドレス一覧を、実回線・デフォルトゲートウェイ付き優先で取得する
    juce::Array<LanAddressInfo> getLocalLanIpv4AddressInfos();

    // ローカル LAN でアクセス可能な IPv4 アドレス一覧を優先順で取得する
    juce::StringArray getLocalLanIpv4Addresses();
}
