#include "NetworkProtocol.h"
#include <algorithm>
#include <cstring>

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <winsock2.h>
 #include <ws2tcpip.h>
 #include <iphlpapi.h>
#endif

namespace NetworkProtocol
{
    namespace
    {
        inline uint32_t rotl32(uint32_t value, unsigned int bits)
        {
            return (value << bits) | (value >> (32u - bits));
        }

        bool isPrivateLanIpv4(const juce::String& ip)
        {
            auto parts = juce::StringArray::fromTokens(ip, ".", {});
            if (parts.size() != 4)
                return false;

            auto a = parts[0].getIntValue();
            auto b = parts[1].getIntValue();

            if (a == 192 && b == 168)
                return true;

            if (a == 10)
                return true;

            if (a == 172 && b >= 16 && b <= 31)
                return true;

            return false;
        }

        bool isLinkLocalOrLoopbackIpv4(const juce::String& ip)
        {
            return ip.startsWith("127.") || ip.startsWith("169.254.") || ip == "0.0.0.0";
        }
    }

    std::array<uint8_t, 20> computeSha1(const void* data, size_t sizeBytes)
    {
        uint32_t h0 = 0x67452301u;
        uint32_t h1 = 0xEFCDAB89u;
        uint32_t h2 = 0x98BADCFEu;
        uint32_t h3 = 0x10325476u;
        uint32_t h4 = 0xC3D2E1F0u;

        const uint64_t bitLength = static_cast<uint64_t>(sizeBytes) * 8ull;
        const size_t paddedSize = ((sizeBytes + 9 + 63) / 64) * 64;
        std::vector<uint8_t> message(paddedSize, 0);

        if (sizeBytes > 0 && data != nullptr)
            std::memcpy(message.data(), data, sizeBytes);

        message[sizeBytes] = 0x80u;
        for (int i = 0; i < 8; ++i)
            message[paddedSize - 1 - static_cast<size_t>(i)] = static_cast<uint8_t>((bitLength >> (i * 8)) & 0xFFu);

        uint32_t w[80];
        for (size_t chunk = 0; chunk < paddedSize; chunk += 64)
        {
            for (int i = 0; i < 16; ++i)
            {
                const size_t offset = chunk + static_cast<size_t>(i) * 4;
                w[i] = (static_cast<uint32_t>(message[offset]) << 24)
                     | (static_cast<uint32_t>(message[offset + 1]) << 16)
                     | (static_cast<uint32_t>(message[offset + 2]) << 8)
                     | static_cast<uint32_t>(message[offset + 3]);
            }

            for (int i = 16; i < 80; ++i)
                w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

            uint32_t a = h0;
            uint32_t b = h1;
            uint32_t c = h2;
            uint32_t d = h3;
            uint32_t e = h4;

            for (int i = 0; i < 80; ++i)
            {
                uint32_t f = 0;
                uint32_t k = 0;

                if (i < 20)
                {
                    f = (b & c) | ((~b) & d);
                    k = 0x5A827999u;
                }
                else if (i < 40)
                {
                    f = b ^ c ^ d;
                    k = 0x6ED9EBA1u;
                }
                else if (i < 60)
                {
                    f = (b & c) | (b & d) | (c & d);
                    k = 0x8F1BBCDCu;
                }
                else
                {
                    f = b ^ c ^ d;
                    k = 0xCA62C1D6u;
                }

                const uint32_t temp = rotl32(a, 5) + f + e + k + w[i];
                e = d;
                d = c;
                c = rotl32(b, 30);
                b = a;
                a = temp;
            }

            h0 += a;
            h1 += b;
            h2 += c;
            h3 += d;
            h4 += e;
        }

        std::array<uint8_t, 20> digest {};
        const uint32_t words[5] = { h0, h1, h2, h3, h4 };

        for (int i = 0; i < 5; ++i)
        {
            digest[static_cast<size_t>(i) * 4 + 0] = static_cast<uint8_t>((words[i] >> 24) & 0xFFu);
            digest[static_cast<size_t>(i) * 4 + 1] = static_cast<uint8_t>((words[i] >> 16) & 0xFFu);
            digest[static_cast<size_t>(i) * 4 + 2] = static_cast<uint8_t>((words[i] >> 8) & 0xFFu);
            digest[static_cast<size_t>(i) * 4 + 3] = static_cast<uint8_t>(words[i] & 0xFFu);
        }

        return digest;
    }

    juce::String computeWebSocketAcceptKey(const juce::String& clientKey)
    {
        auto combined = clientKey.trim() + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
        auto utf8 = combined.toRawUTF8();
        auto digest = computeSha1(utf8, std::strlen(utf8));
        return juce::Base64::toBase64(digest.data(), digest.size());
    }

    juce::String generateWebSocketClientKey()
    {
        uint8_t nonce[16];
        auto& rng = juce::Random::getSystemRandom();
        for (auto& byte : nonce)
            byte = static_cast<uint8_t>(rng.nextInt(256));

        return juce::Base64::toBase64(nonce, sizeof(nonce));
    }

    juce::String urlDecode(const juce::String& encoded)
    {
        juce::MemoryOutputStream bytes;
        auto raw = encoded.toRawUTF8();
        const auto len = std::strlen(raw);

        auto hexValue = [](char c) -> int
        {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };

        for (size_t i = 0; i < len; ++i)
        {
            if (raw[i] == '+')
            {
                bytes.writeByte(' ');
            }
            else if (raw[i] == '%' && i + 2 < len)
            {
                auto hi = hexValue(raw[i + 1]);
                auto lo = hexValue(raw[i + 2]);
                if (hi >= 0 && lo >= 0)
                {
                    bytes.writeByte(static_cast<char>((hi << 4) | lo));
                    i += 2;
                }
                else
                {
                    bytes.writeByte(raw[i]);
                }
            }
            else
            {
                bytes.writeByte(raw[i]);
            }
        }

        return bytes.toUTF8();
    }

    bool parseHttpRequest(const juce::String& headerText, HttpRequest& outRequest)
    {
        outRequest = {};
        auto lines = juce::StringArray::fromLines(headerText);
        if (lines.isEmpty())
            return false;

        auto requestLine = lines[0].trim();
        auto parts = juce::StringArray::fromTokens(requestLine, " ", {});
        if (parts.size() < 2)
            return false;

        outRequest.method = parts[0].trim().toUpperCase();
        outRequest.rawTarget = parts[1].trim();

        auto queryIndex = outRequest.rawTarget.indexOfChar('?');
        if (queryIndex >= 0)
        {
            outRequest.path = outRequest.rawTarget.substring(0, queryIndex);
            auto queryString = outRequest.rawTarget.substring(queryIndex + 1);
            auto pairs = juce::StringArray::fromTokens(queryString, "&", {});

            for (const auto& pair : pairs)
            {
                if (pair.isEmpty())
                    continue;

                auto eq = pair.indexOfChar('=');
                if (eq >= 0)
                {
                    auto key = urlDecode(pair.substring(0, eq));
                    auto value = urlDecode(pair.substring(eq + 1));
                    outRequest.queryParams.set(key, value);
                }
                else
                {
                    outRequest.queryParams.set(urlDecode(pair), {});
                }
            }
        }
        else
        {
            outRequest.path = outRequest.rawTarget;
        }

        for (int index = 1; index < lines.size(); ++index)
        {
            auto line = lines[index].trim();
            if (line.isEmpty())
                continue;

            auto colon = line.indexOfChar(':');
            if (colon <= 0)
                continue;

            auto key = line.substring(0, colon).trim().toLowerCase();
            auto value = line.substring(colon + 1).trim();
            outRequest.headers.set(key, value);
        }

        return outRequest.method.isNotEmpty() && outRequest.path.isNotEmpty();
    }

    juce::MemoryBlock buildHttpResponse(int statusCode,
                                        const juce::String& statusReason,
                                        const juce::String& contentType,
                                        const juce::String& bodyUtf8,
                                        const juce::StringPairArray& extraHeaders)
    {
        auto bodyBytes = bodyUtf8.toRawUTF8();
        const auto bodyLen = std::strlen(bodyBytes);

        juce::String header;
        header << "HTTP/1.1 " << statusCode << " " << statusReason << "\r\n";
        header << "Content-Type: " << contentType << "\r\n";
        header << "Content-Length: " << static_cast<juce::int64>(bodyLen) << "\r\n";
        header << "Cache-Control: no-store\r\n";
        header << "Connection: close\r\n";

        for (auto& key : extraHeaders.getAllKeys())
            header << key << ": " << extraHeaders.getValue(key, {}) << "\r\n";

        header << "\r\n";

        auto headerUtf8 = header.toRawUTF8();
        const auto headerLen = std::strlen(headerUtf8);

        juce::MemoryBlock block;
        block.ensureSize(headerLen + bodyLen);
        block.copyFrom(headerUtf8, 0, headerLen);
        if (bodyLen > 0)
            block.copyFrom(bodyBytes, static_cast<int>(headerLen), bodyLen);

        return block;
    }

    juce::MemoryBlock buildWebSocketUpgradeResponse(const juce::String& clientKey)
    {
        auto acceptKey = computeWebSocketAcceptKey(clientKey);
        juce::String response;
        response << "HTTP/1.1 101 Switching Protocols\r\n";
        response << "Upgrade: websocket\r\n";
        response << "Connection: Upgrade\r\n";
        response << "Sec-WebSocket-Accept: " << acceptKey << "\r\n";
        response << "\r\n";

        auto utf8 = response.toRawUTF8();
        return juce::MemoryBlock(utf8, std::strlen(utf8));
    }

    juce::MemoryBlock buildWebSocketClientHandshake(const juce::String& hostHeader,
                                                    const juce::String& targetPathWithQuery,
                                                    const juce::String& clientKey)
    {
        juce::String request;
        request << "GET " << targetPathWithQuery << " HTTP/1.1\r\n";
        request << "Host: " << hostHeader << "\r\n";
        request << "Upgrade: websocket\r\n";
        request << "Connection: Upgrade\r\n";
        request << "Sec-WebSocket-Key: " << clientKey << "\r\n";
        request << "Sec-WebSocket-Version: 13\r\n";
        request << "\r\n";

        auto utf8 = request.toRawUTF8();
        return juce::MemoryBlock(utf8, std::strlen(utf8));
    }

    bool verifyWebSocketServerHandshake(const juce::String& responseHeaderText,
                                        const juce::String& expectedClientKey)
    {
        auto lines = juce::StringArray::fromLines(responseHeaderText);
        if (lines.isEmpty())
            return false;

        auto statusLine = lines[0].trim();
        if (!statusLine.startsWithIgnoreCase("HTTP/1.1 101") && !statusLine.startsWithIgnoreCase("HTTP/1.0 101"))
            return false;

        juce::String acceptHeader;
        for (int i = 1; i < lines.size(); ++i)
        {
            auto line = lines[i].trim();
            auto colon = line.indexOfChar(':');
            if (colon <= 0)
                continue;

            auto key = line.substring(0, colon).trim().toLowerCase();
            if (key == "sec-websocket-accept")
                acceptHeader = line.substring(colon + 1).trim();
        }

        return acceptHeader == computeWebSocketAcceptKey(expectedClientKey);
    }

    juce::MemoryBlock encodeWebSocketFrame(WebSocketOpcode opcode,
                                           const void* payloadData,
                                           size_t payloadSize,
                                           bool masked)
    {
        juce::MemoryBlock frame;
        frame.ensureSize(14 + payloadSize);
        frame.setSize(0);

        const uint8_t firstByte = static_cast<uint8_t>(0x80u | (static_cast<uint8_t>(opcode) & 0x0Fu));
        frame.append(&firstByte, 1);

        const uint8_t maskBit = masked ? 0x80u : 0x00u;

        if (payloadSize < 126)
        {
            const uint8_t b = static_cast<uint8_t>(maskBit | payloadSize);
            frame.append(&b, 1);
        }
        else if (payloadSize <= 0xFFFFu)
        {
            const uint8_t b = static_cast<uint8_t>(maskBit | 126u);
            const uint8_t ext[2] = {
                static_cast<uint8_t>((payloadSize >> 8) & 0xFFu),
                static_cast<uint8_t>(payloadSize & 0xFFu)
            };
            frame.append(&b, 1);
            frame.append(ext, 2);
        }
        else
        {
            const uint8_t b = static_cast<uint8_t>(maskBit | 127u);
            const uint64_t len64 = static_cast<uint64_t>(payloadSize);
            uint8_t ext[8];
            for (int i = 0; i < 8; ++i)
                ext[7 - i] = static_cast<uint8_t>((len64 >> (i * 8)) & 0xFFu);
            frame.append(&b, 1);
            frame.append(ext, 8);
        }

        if (masked)
        {
            uint8_t maskKey[4];
            auto& rng = juce::Random::getSystemRandom();
            for (auto& byte : maskKey)
                byte = static_cast<uint8_t>(rng.nextInt(256));

            frame.append(maskKey, 4);

            if (payloadSize > 0 && payloadData != nullptr)
            {
                const auto* src = static_cast<const uint8_t*>(payloadData);
                const size_t startOffset = frame.getSize();
                frame.setSize(startOffset + payloadSize);
                auto* dst = static_cast<uint8_t*>(frame.getData()) + startOffset;

                for (size_t i = 0; i < payloadSize; ++i)
                    dst[i] = src[i] ^ maskKey[i & 3u];
            }
        }
        else if (payloadSize > 0 && payloadData != nullptr)
        {
            frame.append(payloadData, payloadSize);
        }

        return frame;
    }

    juce::MemoryBlock encodeWebSocketTextFrame(const juce::String& textUtf8, bool masked)
    {
        auto raw = textUtf8.toRawUTF8();
        return encodeWebSocketFrame(WebSocketOpcode::text, raw, std::strlen(raw), masked);
    }

    FrameParseResult tryDecodeWebSocketFrame(juce::MemoryBlock& buffer,
                                             WebSocketFrame& outFrame,
                                             bool requireMasked,
                                             size_t maxPayloadBytes)
    {
        const size_t available = buffer.getSize();
        if (available < 2)
            return FrameParseResult::incomplete;

        const auto* bytes = static_cast<const uint8_t*>(buffer.getData());
        const bool fin = (bytes[0] & 0x80u) != 0;
        const uint8_t rsv = bytes[0] & 0x70u;
        const uint8_t opcodeVal = bytes[0] & 0x0Fu;

        if (rsv != 0)
            return FrameParseResult::protocolError;

        const bool masked = (bytes[1] & 0x80u) != 0;
        if (requireMasked && !masked)
            return FrameParseResult::protocolError;

        uint64_t payloadLen = bytes[1] & 0x7Fu;
        size_t offset = 2;

        if (payloadLen == 126)
        {
            if (available < offset + 2)
                return FrameParseResult::incomplete;

            payloadLen = (static_cast<uint64_t>(bytes[offset]) << 8)
                       | static_cast<uint64_t>(bytes[offset + 1]);
            offset += 2;
        }
        else if (payloadLen == 127)
        {
            if (available < offset + 8)
                return FrameParseResult::incomplete;

            if ((bytes[offset] & 0x80u) != 0)
                return FrameParseResult::protocolError;

            payloadLen = 0;
            for (int i = 0; i < 8; ++i)
                payloadLen = (payloadLen << 8) | static_cast<uint64_t>(bytes[offset + static_cast<size_t>(i)]);
            offset += 8;
        }

        if (payloadLen > maxPayloadBytes)
            return FrameParseResult::protocolError;

        uint8_t maskKey[4] = {};
        if (masked)
        {
            if (available < offset + 4)
                return FrameParseResult::incomplete;

            std::memcpy(maskKey, bytes + offset, 4);
            offset += 4;
        }

        const size_t totalFrameSize = offset + static_cast<size_t>(payloadLen);
        if (available < totalFrameSize)
            return FrameParseResult::incomplete;

        outFrame.fin = fin;
        outFrame.opcode = static_cast<WebSocketOpcode>(opcodeVal);
        outFrame.payload.setSize(static_cast<size_t>(payloadLen));

        if (payloadLen > 0)
        {
            auto* dst = static_cast<uint8_t*>(outFrame.payload.getData());
            const auto* src = bytes + offset;

            if (masked)
            {
                for (size_t i = 0; i < static_cast<size_t>(payloadLen); ++i)
                    dst[i] = src[i] ^ maskKey[i & 3u];
            }
            else
            {
                std::memcpy(dst, src, static_cast<size_t>(payloadLen));
            }
        }

        buffer.removeSection(0, totalFrameSize);
        return FrameParseResult::frameReady;
    }

    bool writeAllToSocket(juce::StreamingSocket& socket, const void* data, int numBytes)
    {
        if (numBytes <= 0)
            return true;

        const auto* ptr = static_cast<const uint8_t*>(data);
        int writtenTotal = 0;

        while (writtenTotal < numBytes)
        {
            // JUCE の waitUntilReady(false) は内部の readLock を try-lock するため、
            // 受信スレッドが waitUntilReady(true) で待機中だと -1 を返してしまう。
            // TCP ソケットは全二重であり socket.write() (::send) は readLock を使わず安全に並列送信できる。
            auto written = socket.write(ptr + writtenTotal, numBytes - writtenTotal);
            if (written <= 0)
                return false;

            writtenTotal += written;
        }

        return true;
    }

    juce::Array<LanAddressInfo> getLocalLanIpv4AddressInfos()
    {
        juce::Array<LanAddressInfo> results;

#if JUCE_WINDOWS
        ULONG bufferSize = 16384;
        std::vector<uint8_t> buffer(bufferSize);
        const ULONG flags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;

        ULONG ret = GetAdaptersAddresses(AF_INET, flags, nullptr,
                                         reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()),
                                         &bufferSize);
        if (ret == ERROR_BUFFER_OVERFLOW)
        {
            buffer.resize(bufferSize);
            ret = GetAdaptersAddresses(AF_INET, flags, nullptr,
                                       reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data()),
                                       &bufferSize);
        }

        if (ret == NO_ERROR)
        {
            auto isVirtualName = [](const juce::String& name, const juce::String& desc, ULONG ifType)
            {
                if (ifType == IF_TYPE_TUNNEL)
                    return true;

                auto lower = (name + " " + desc).toLowerCase();
                return lower.contains("vethernet")
                    || lower.contains("hyper-v")
                    || lower.contains("wsl")
                    || lower.contains("virtual")
                    || lower.contains("vmware")
                    || lower.contains("vbox")
                    || lower.contains("docker")
                    || lower.contains("tailscale")
                    || lower.contains("wireguard")
                    || lower.contains("zerotier")
                    || lower.contains("tap-")
                    || lower.contains("tunnel")
                    || lower.contains("bluetooth");
            };

            for (auto* adapter = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buffer.data());
                 adapter != nullptr;
                 adapter = adapter->Next)
            {
                if (adapter->OperStatus != IfOperStatusUp)
                    continue;

                if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
                    continue;

                const juce::String friendlyName = adapter->FriendlyName != nullptr
                    ? juce::String(adapter->FriendlyName)
                    : juce::String();
                const juce::String description = adapter->Description != nullptr
                    ? juce::String(adapter->Description)
                    : juce::String();
                const bool hasGateway = (adapter->FirstGatewayAddress != nullptr);
                const bool virtualAdapter = isVirtualName(friendlyName, description, adapter->IfType);

                for (auto* unicast = adapter->FirstUnicastAddress;
                     unicast != nullptr;
                     unicast = unicast->Next)
                {
                    if (unicast->Address.lpSockaddr == nullptr
                        || unicast->Address.lpSockaddr->sa_family != AF_INET)
                        continue;

                    char ipBuf[INET_ADDRSTRLEN] = {};
                    const auto* sin = reinterpret_cast<const sockaddr_in*>(unicast->Address.lpSockaddr);
                    if (inet_ntop(AF_INET, const_cast<in_addr*>(&sin->sin_addr), ipBuf, sizeof(ipBuf)) == nullptr)
                        continue;

                    juce::String ip(ipBuf);
                    if (isLinkLocalOrLoopbackIpv4(ip))
                        continue;

                    bool alreadyExists = false;
                    for (const auto& existing : results)
                    {
                        if (existing.ip == ip)
                        {
                            alreadyExists = true;
                            break;
                        }
                    }
                    if (alreadyExists)
                        continue;

                    LanAddressInfo info;
                    info.ip = ip;
                    info.adapterName = friendlyName;
                    info.hasDefaultGateway = hasGateway;
                    info.isVirtualOrTunnel = virtualAdapter;
                    results.add(info);
                }
            }
        }
#endif

        if (results.isEmpty())
        {
            juce::Array<juce::IPAddress> addresses;
            juce::IPAddress::findAllAddresses(addresses, false);

            for (const auto& address : addresses)
            {
                auto text = address.toString();
                if (text.containsChar(':') || isLinkLocalOrLoopbackIpv4(text))
                    continue;

                LanAddressInfo info;
                info.ip = text;
                info.hasDefaultGateway = isPrivateLanIpv4(text);
                results.add(info);
            }
        }

        auto rankFor = [](const LanAddressInfo& info) -> int
        {
            int score = 0;
            if (!info.isVirtualOrTunnel) score += 100;
            if (info.hasDefaultGateway)  score += 50;
            if (isPrivateLanIpv4(info.ip)) score += 20;
            if (info.adapterName.containsIgnoreCase("wi-fi") || info.adapterName.containsIgnoreCase("wifi"))
                score += 5;
            return score;
        };

        std::stable_sort(results.begin(), results.end(), [&](const LanAddressInfo& a, const LanAddressInfo& b)
        {
            return rankFor(a) > rankFor(b);
        });

        if (results.isEmpty())
        {
            LanAddressInfo loopback;
            loopback.ip = "127.0.0.1";
            loopback.adapterName = "Loopback";
            results.add(loopback);
        }

        return results;
    }

    juce::StringArray getLocalLanIpv4Addresses()
    {
        juce::StringArray result;
        for (const auto& info : getLocalLanIpv4AddressInfos())
            result.addIfNotAlreadyThere(info.ip);
        return result;
    }
}
