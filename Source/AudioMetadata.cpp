#include "AudioMetadata.h"
#include "Utf8Text.h"

#include <cstring>
#include <vector>

#if JUCE_WINDOWS
#include <objbase.h>
#include <propkey.h>
#include <propsys.h>
#include <shobjidl.h>
#endif

namespace
{
    constexpr juce::int64 maxMetadataBlockBytes = 4 * 1024 * 1024;
    constexpr juce::uint32 maxVorbisCommentCount = 4096;

    void appendUniqueTrimmed(juce::StringArray& destination, const juce::String& value)
    {
        auto trimmed = value.trim();
        if (trimmed.isNotEmpty())
            destination.addIfNotAlreadyThere(trimmed);
    }

    bool skipStreamBytes(juce::FileInputStream& stream, juce::int64 bytesToSkip)
    {
        if (bytesToSkip < 0)
            return false;

        auto currentPos = stream.getPosition();
        auto totalLength = stream.getTotalLength();
        if (totalLength >= 0 && bytesToSkip > totalLength - currentPos)
            return false;

        return stream.setPosition(currentPos + bytesToSkip);
    }

    juce::uint32 readUint32LE(const juce::uint8* data) noexcept
    {
        return static_cast<juce::uint32>(data[0])
             | (static_cast<juce::uint32>(data[1]) << 8)
             | (static_cast<juce::uint32>(data[2]) << 16)
             | (static_cast<juce::uint32>(data[3]) << 24);
    }

    juce::uint32 readUint32BE(const juce::uint8* data) noexcept
    {
        return (static_cast<juce::uint32>(data[0]) << 24)
             | (static_cast<juce::uint32>(data[1]) << 16)
             | (static_cast<juce::uint32>(data[2]) << 8)
             | static_cast<juce::uint32>(data[3]);
    }

    juce::uint32 readUint24BE(const juce::uint8* data) noexcept
    {
        return (static_cast<juce::uint32>(data[0]) << 16)
             | (static_cast<juce::uint32>(data[1]) << 8)
             | static_cast<juce::uint32>(data[2]);
    }

    juce::uint32 readSyncSafeUint32(const juce::uint8* data) noexcept
    {
        return ((static_cast<juce::uint32>(data[0]) & 0x7fu) << 21)
             | ((static_cast<juce::uint32>(data[1]) & 0x7fu) << 14)
             | ((static_cast<juce::uint32>(data[2]) & 0x7fu) << 7)
             | (static_cast<juce::uint32>(data[3]) & 0x7fu);
    }

    // Vorbis Comment バイナリブロック(vendor長 + vendor + comment数 + 各comment)から
    // ARTIST(無ければALBUMARTIST)をUTF-8として抽出する。
    juce::String parseArtistFromVorbisCommentBlock(const juce::uint8* data, size_t size)
    {
        if (data == nullptr || size < 8)
            return {};

        size_t offset = 0;
        auto vendorLength = static_cast<size_t>(readUint32LE(data + offset));
        offset += 4;

        if (vendorLength > size - offset || size - offset - vendorLength < 4)
            return {};

        offset += vendorLength;

        auto commentCount = readUint32LE(data + offset);
        offset += 4;

        if (commentCount > maxVorbisCommentCount)
            commentCount = maxVorbisCommentCount;

        juce::StringArray artists;
        juce::StringArray albumArtists;

        for (juce::uint32 index = 0; index < commentCount; ++index)
        {
            if (size - offset < 4)
                break;

            auto commentLength = static_cast<size_t>(readUint32LE(data + offset));
            offset += 4;

            if (commentLength > size - offset)
                break;

            const auto* entryBytes = reinterpret_cast<const char*>(data + offset);
            offset += commentLength;

            const void* equalsPtr = std::memchr(entryBytes, '=', commentLength);
            if (equalsPtr == nullptr)
                continue;

            auto keyLength = static_cast<size_t>(static_cast<const char*>(equalsPtr) - entryBytes);
            auto valueOffset = keyLength + 1;
            if (valueOffset >= commentLength)
                continue;

            auto key = juce::String::fromUTF8(entryBytes, static_cast<int>(keyLength)).trim().toUpperCase();
            if (key == "ARTIST")
            {
                auto value = juce::String::fromUTF8(entryBytes + valueOffset,
                                                    static_cast<int>(commentLength - valueOffset));
                appendUniqueTrimmed(artists, value);
            }
            else if (key == "ALBUMARTIST" || key == "ALBUM ARTIST")
            {
                auto value = juce::String::fromUTF8(entryBytes + valueOffset,
                                                    static_cast<int>(commentLength - valueOffset));
                appendUniqueTrimmed(albumArtists, value);
            }
        }

        if (!artists.isEmpty())
            return artists.joinIntoString(", ");

        if (!albumArtists.isEmpty())
            return albumArtists.joinIntoString(", ");

        return {};
    }

    // Oggコンテナ(.ogg / .opus)の先頭数パケットからVorbis Commentヘッダを探す。
    juce::String readArtistFromOggFile(const juce::File& file)
    {
        juce::FileInputStream stream(file);
        if (!stream.openedOk())
            return {};

        std::vector<juce::uint8> currentPacket;
        int completedPackets = 0;
        constexpr int maxPagesToScan = 64;
        constexpr int maxPacketsToScan = 4;

        for (int pageIndex = 0; pageIndex < maxPagesToScan && completedPackets < maxPacketsToScan; ++pageIndex)
        {
            juce::uint8 pageHeader[27] {};
            if (stream.read(pageHeader, 27) != 27)
                break;

            if (std::memcmp(pageHeader, "OggS", 4) != 0)
                break;

            auto segmentCount = static_cast<int>(pageHeader[26]);
            juce::uint8 segmentTable[255] {};
            if (segmentCount > 0 && stream.read(segmentTable, segmentCount) != segmentCount)
                break;

            for (int seg = 0; seg < segmentCount; ++seg)
            {
                auto segLen = static_cast<size_t>(segmentTable[seg]);
                if (segLen > 0)
                {
                    if (currentPacket.size() + segLen <= static_cast<size_t>(maxMetadataBlockBytes))
                    {
                        auto previousSize = currentPacket.size();
                        currentPacket.resize(previousSize + segLen);
                        if (stream.read(currentPacket.data() + previousSize, static_cast<int>(segLen)) != static_cast<int>(segLen))
                            return {};
                    }
                    else
                    {
                        if (!skipStreamBytes(stream, static_cast<juce::int64>(segLen)))
                            return {};
                    }
                }

                // セグメント長が255未満ならパケット終端
                if (segLen < 255)
                {
                    ++completedPackets;

                    if (currentPacket.size() > 7
                        && currentPacket[0] == 0x03
                        && std::memcmp(currentPacket.data() + 1, "vorbis", 6) == 0)
                    {
                        return parseArtistFromVorbisCommentBlock(currentPacket.data() + 7,
                                                                 currentPacket.size() - 7);
                    }

                    if (currentPacket.size() > 8
                        && std::memcmp(currentPacket.data(), "OpusTags", 8) == 0)
                    {
                        return parseArtistFromVorbisCommentBlock(currentPacket.data() + 8,
                                                                 currentPacket.size() - 8);
                    }

                    currentPacket.clear();
                    if (completedPackets >= maxPacketsToScan)
                        break;
                }
            }
        }

        return {};
    }

    // FLACファイル先頭のVORBIS_COMMENTメタデータブロックからアーティスト名を取得する。
    juce::String readArtistFromFlacFile(const juce::File& file)
    {
        juce::FileInputStream stream(file);
        if (!stream.openedOk())
            return {};

        juce::uint8 magic[4] {};
        if (stream.read(magic, 4) != 4 || std::memcmp(magic, "fLaC", 4) != 0)
            return {};

        constexpr int maxBlocks = 64;
        for (int blockIndex = 0; blockIndex < maxBlocks; ++blockIndex)
        {
            juce::uint8 blockHeader[4] {};
            if (stream.read(blockHeader, 4) != 4)
                break;

            bool isLastBlock = (blockHeader[0] & 0x80u) != 0;
            int blockType = static_cast<int>(blockHeader[0] & 0x7fu);
            auto blockLength = readUint24BE(blockHeader + 1);

            if (blockType == 4 && blockLength <= static_cast<juce::uint32>(maxMetadataBlockBytes))
            {
                std::vector<juce::uint8> blockData(blockLength);
                if (stream.read(blockData.data(), static_cast<int>(blockLength)) == static_cast<int>(blockLength))
                    return parseArtistFromVorbisCommentBlock(blockData.data(), blockData.size());
                break;
            }

            if (!skipStreamBytes(stream, static_cast<juce::int64>(blockLength)))
                break;

            if (isLastBlock)
                break;
        }

        return {};
    }

    juce::String decodeId3TextFrame(const juce::uint8* data, size_t size)
    {
        if (data == nullptr || size < 2)
            return {};

        auto encoding = data[0];
        const auto* payload = data + 1;
        auto payloadSize = size - 1;
        juce::StringArray parts;

        if (encoding == 0)
        {
            // ISO-8859-1 (NUL区切りで複数値を持つことがある)
            juce::String current;
            for (size_t i = 0; i < payloadSize; ++i)
            {
                if (payload[i] == 0)
                {
                    appendUniqueTrimmed(parts, current);
                    current.clear();
                }
                else
                {
                    current += static_cast<juce::juce_wchar>(payload[i]);
                }
            }
            appendUniqueTrimmed(parts, current);
        }
        else if (encoding == 3)
        {
            // UTF-8 (NUL区切り)
            size_t start = 0;
            while (start < payloadSize)
            {
                size_t end = start;
                while (end < payloadSize && payload[end] != 0)
                    ++end;

                if (end > start)
                {
                    appendUniqueTrimmed(parts,
                                        juce::String::fromUTF8(reinterpret_cast<const char*>(payload + start),
                                                               static_cast<int>(end - start)));
                }

                start = end + 1;
            }
        }
        else if (encoding == 1 || encoding == 2)
        {
            // UTF-16 with BOM (encoding == 1) / UTF-16BE (encoding == 2)
            bool littleEndian = false;
            size_t start = 0;

            if (encoding == 1 && payloadSize >= 2)
            {
                if (payload[0] == 0xff && payload[1] == 0xfe)
                {
                    littleEndian = true;
                    start = 2;
                }
                else if (payload[0] == 0xfe && payload[1] == 0xff)
                {
                    littleEndian = false;
                    start = 2;
                }
            }

            std::vector<juce::CharPointer_UTF16::CharType> units;
            for (size_t i = start; i + 1 < payloadSize; i += 2)
            {
                juce::uint16 codeUnit = littleEndian
                    ? static_cast<juce::uint16>(payload[i] | (payload[i + 1] << 8))
                    : static_cast<juce::uint16>((payload[i] << 8) | payload[i + 1]);

                if (codeUnit == 0)
                {
                    if (!units.empty())
                    {
                        units.push_back(0);
                        appendUniqueTrimmed(parts, juce::String(juce::CharPointer_UTF16(units.data())));
                        units.clear();
                    }

                    // ID3v2.4の複数値では次の文字列にもBOMが付く場合がある
                    if (encoding == 1 && i + 3 < payloadSize)
                    {
                        if (payload[i + 2] == 0xff && payload[i + 3] == 0xfe)
                        {
                            littleEndian = true;
                            i += 2;
                        }
                        else if (payload[i + 2] == 0xfe && payload[i + 3] == 0xff)
                        {
                            littleEndian = false;
                            i += 2;
                        }
                    }
                }
                else
                {
                    units.push_back(static_cast<juce::CharPointer_UTF16::CharType>(codeUnit));
                }
            }

            if (!units.empty())
            {
                units.push_back(0);
                appendUniqueTrimmed(parts, juce::String(juce::CharPointer_UTF16(units.data())));
            }
        }

        return parts.joinIntoString(", ");
    }

    juce::String parseArtistFromId3v2Bytes(const juce::uint8* data, size_t size)
    {
        if (data == nullptr || size < 10 || std::memcmp(data, "ID3", 3) != 0)
            return {};

        auto majorVersion = data[3];
        if (majorVersion < 2 || majorVersion > 4)
            return {};

        auto flags = data[5];
        auto tagBodySize = static_cast<size_t>(readSyncSafeUint32(data + 6));
        auto endOffset = juce::jmin(size, static_cast<size_t>(10) + tagBodySize);
        size_t offset = 10;

        // 拡張ヘッダがあればスキップ
        if ((flags & 0x40u) != 0 && majorVersion >= 3 && offset + 4 <= endOffset)
        {
            size_t extSize = (majorVersion == 4)
                ? static_cast<size_t>(readSyncSafeUint32(data + offset))
                : static_cast<size_t>(readUint32BE(data + offset)) + 4;

            if (extSize > endOffset - offset)
                return {};

            offset += extSize;
        }

        juce::String primaryArtist;
        juce::String fallbackAlbumArtist;

        const size_t frameHeaderSize = (majorVersion == 2) ? 6u : 10u;

        while (offset + frameHeaderSize <= endOffset)
        {
            if (data[offset] == 0)
                break;

            juce::String frameId;
            size_t frameSize = 0;

            if (majorVersion == 2)
            {
                frameId = juce::String::fromUTF8(reinterpret_cast<const char*>(data + offset), 3);
                frameSize = static_cast<size_t>(readUint24BE(data + offset + 3));
            }
            else
            {
                frameId = juce::String::fromUTF8(reinterpret_cast<const char*>(data + offset), 4);
                frameSize = (majorVersion == 4)
                    ? static_cast<size_t>(readSyncSafeUint32(data + offset + 4))
                    : static_cast<size_t>(readUint32BE(data + offset + 4));
            }

            offset += frameHeaderSize;
            if (frameSize == 0 || frameSize > endOffset - offset)
                break;

            if (frameId == "TPE1" || frameId == "TP1")
            {
                auto value = decodeId3TextFrame(data + offset, frameSize);
                if (value.isNotEmpty())
                {
                    primaryArtist = value;
                    break;
                }
            }
            else if ((frameId == "TPE2" || frameId == "TP2") && fallbackAlbumArtist.isEmpty())
            {
                fallbackAlbumArtist = decodeId3TextFrame(data + offset, frameSize);
            }

            offset += frameSize;
        }

        return primaryArtist.isNotEmpty() ? primaryArtist : fallbackAlbumArtist;
    }

    juce::String readArtistFromId3v2File(const juce::File& file)
    {
        juce::FileInputStream stream(file);
        if (!stream.openedOk())
            return {};

        juce::uint8 header[10] {};
        if (stream.read(header, 10) != 10 || std::memcmp(header, "ID3", 3) != 0)
            return {};

        auto tagBodySize = static_cast<size_t>(readSyncSafeUint32(header + 6));
        if (tagBodySize == 0 || tagBodySize > static_cast<size_t>(maxMetadataBlockBytes))
            return {};

        std::vector<juce::uint8> tagData(10 + tagBodySize);
        std::memcpy(tagData.data(), header, 10);

        auto bytesRead = stream.read(tagData.data() + 10, static_cast<int>(tagBodySize));
        if (bytesRead <= 0)
            return {};

        return parseArtistFromId3v2Bytes(tagData.data(), 10 + static_cast<size_t>(bytesRead));
    }

    // AIFF(.aif / .aiff)のAUTHチャンクまたはID3チャンクからアーティスト名を取得する。
    juce::String readArtistFromAiffFile(const juce::File& file)
    {
        juce::FileInputStream stream(file);
        if (!stream.openedOk())
            return {};

        juce::uint8 formHeader[12] {};
        if (stream.read(formHeader, 12) != 12)
            return {};

        if (std::memcmp(formHeader, "FORM", 4) != 0)
            return {};

        if (std::memcmp(formHeader + 8, "AIFF", 4) != 0 && std::memcmp(formHeader + 8, "AIFC", 4) != 0)
            return {};

        juce::String authArtist;

        constexpr int maxChunks = 128;
        for (int chunkIndex = 0; chunkIndex < maxChunks && !stream.isExhausted(); ++chunkIndex)
        {
            juce::uint8 chunkHeader[8] {};
            if (stream.read(chunkHeader, 8) != 8)
                break;

            auto chunkSize = static_cast<juce::int64>(readUint32BE(chunkHeader + 4));
            auto paddedSize = chunkSize + (chunkSize & 1);

            if (std::memcmp(chunkHeader, "ID3 ", 4) == 0 && chunkSize > 10 && chunkSize <= maxMetadataBlockBytes)
            {
                std::vector<juce::uint8> id3Data(static_cast<size_t>(chunkSize));
                if (stream.read(id3Data.data(), static_cast<int>(chunkSize)) == static_cast<int>(chunkSize))
                {
                    auto id3Artist = parseArtistFromId3v2Bytes(id3Data.data(), id3Data.size());
                    if (id3Artist.isNotEmpty())
                        return id3Artist;
                }

                if ((chunkSize & 1) != 0)
                    skipStreamBytes(stream, 1);

                continue;
            }

            if (std::memcmp(chunkHeader, "AUTH", 4) == 0 && chunkSize > 0 && chunkSize <= 4096)
            {
                std::vector<char> textBytes(static_cast<size_t>(chunkSize));
                if (stream.read(textBytes.data(), static_cast<int>(chunkSize)) == static_cast<int>(chunkSize))
                {
                    auto candidate = juce::String::fromUTF8(textBytes.data(), static_cast<int>(chunkSize)).trim();
                    if (candidate.isNotEmpty())
                        authArtist = candidate;
                }

                if ((chunkSize & 1) != 0)
                    skipStreamBytes(stream, 1);

                continue;
            }

            if (!skipStreamBytes(stream, paddedSize))
                break;
        }

        return authArtist;
    }

#if JUCE_WINDOWS
    class ScopedComInitializer
    {
    public:
        ScopedComInitializer()
        {
            auto hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            shouldUninitialize = SUCCEEDED(hr);
        }

        ~ScopedComInitializer()
        {
            if (shouldUninitialize)
                ::CoUninitialize();
        }

    private:
        bool shouldUninitialize = false;
    };

    juce::String extractPropertyStoreString(IPropertyStore* propertyStore, const PROPERTYKEY& key)
    {
        if (propertyStore == nullptr)
            return {};

        PROPVARIANT value;
        PropVariantInit(&value);

        juce::String result;

        if (SUCCEEDED(propertyStore->GetValue(key, &value)))
        {
            if (value.vt == VT_LPWSTR && value.pwszVal != nullptr)
            {
                result = juce::String(value.pwszVal).trim();
            }
            else if (value.vt == VT_BSTR && value.bstrVal != nullptr)
            {
                result = juce::String(value.bstrVal).trim();
            }
            else if (value.vt == (VT_VECTOR | VT_LPWSTR))
            {
                juce::StringArray items;
                for (ULONG i = 0; i < value.calpwstr.cElems; ++i)
                {
                    if (value.calpwstr.pElems[i] != nullptr)
                        appendUniqueTrimmed(items, juce::String(value.calpwstr.pElems[i]));
                }
                result = items.joinIntoString(", ");
            }
            else if (value.vt == (VT_VECTOR | VT_BSTR))
            {
                juce::StringArray items;
                for (ULONG i = 0; i < value.cabstr.cElems; ++i)
                {
                    if (value.cabstr.pElems[i] != nullptr)
                        appendUniqueTrimmed(items, juce::String(value.cabstr.pElems[i]));
                }
                result = items.joinIntoString(", ");
            }
        }

        PropVariantClear(&value);
        return result;
    }

    // Windows Shell Property Systemを使ってアーティスト名を取得する。
    // MP3 / M4A / MP4 / AAC / WAV / FLAC / WMA などエクスプローラのプロパティ詳細と同等の結果が得られる。
    juce::String readArtistFromWindowsPropertyStore(const juce::File& file)
    {
        ScopedComInitializer comInitializer;

        IPropertyStore* rawStore = nullptr;
        auto filePath = file.getFullPathName();
        auto hr = ::SHGetPropertyStoreFromParsingName(filePath.toWideCharPointer(),
                                                      nullptr,
                                                      GPS_DEFAULT,
                                                      IID_PPV_ARGS(&rawStore));
        if (FAILED(hr) || rawStore == nullptr)
            return {};

        struct StoreReleaser
        {
            IPropertyStore* store;
            ~StoreReleaser() { if (store != nullptr) store->Release(); }
        } releaser { rawStore };

        if (auto artist = extractPropertyStoreString(rawStore, PKEY_Music_Artist); artist.isNotEmpty())
            return artist;

        if (auto albumArtist = extractPropertyStoreString(rawStore, PKEY_Music_AlbumArtist); albumArtist.isNotEmpty())
            return albumArtist;

        if (auto author = extractPropertyStoreString(rawStore, PKEY_Author); author.isNotEmpty())
            return author;

        return {};
    }
#endif

    juce::String readArtistFromAudioFormatReader(const juce::File& file, juce::AudioFormatManager& formatManager)
    {
        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
        if (reader == nullptr)
            return {};

        const auto& metadata = reader->metadataValues;
        if (metadata.size() == 0)
            return {};

        static const char* const preferredKeys[] =
        {
            "artist",
            "ARTIST",
            "Artist",
            juce::WavAudioFormat::riffInfoArtist,
            juce::OggVorbisAudioFormat::id3artist,
            "albumArtist",
            "ALBUMARTIST",
            "author",
            "Author"
        };

        for (const auto* key : preferredKeys)
        {
            auto value = metadata.getValue(key, {}).trim();
            if (value.isNotEmpty())
                return value;
        }

        // 大文字小文字の違いも吸収して検索する
        const auto& keys = metadata.getAllKeys();
        const auto& values = metadata.getAllValues();

        for (int index = 0; index < keys.size(); ++index)
        {
            auto lowerKey = keys[index].toLowerCase();
            if (lowerKey == "artist" || lowerKey == "albumartist" || lowerKey == "album artist"
                || lowerKey == "iart" || lowerKey == "id3artist" || lowerKey == "author")
            {
                auto value = values[index].trim();
                if (value.isNotEmpty())
                    return value;
            }
        }

        return {};
    }
}

namespace AudioMetadata
{
    juce::String readArtistName(const juce::File& file, juce::AudioFormatManager& formatManager)
    {
        if (!file.existsAsFile())
            return {};

#if JUCE_WINDOWS
        if (auto artist = readArtistFromWindowsPropertyStore(file); artist.isNotEmpty())
            return artist;
#endif

        if (file.hasFileExtension("ogg;opus"))
        {
            if (auto artist = readArtistFromOggFile(file); artist.isNotEmpty())
                return artist;
        }
        else if (file.hasFileExtension("flac"))
        {
            if (auto artist = readArtistFromFlacFile(file); artist.isNotEmpty())
                return artist;
        }
        else if (file.hasFileExtension("aif;aiff"))
        {
            if (auto artist = readArtistFromAiffFile(file); artist.isNotEmpty())
                return artist;
        }
        else if (file.hasFileExtension("mp3"))
        {
            if (auto artist = readArtistFromId3v2File(file); artist.isNotEmpty())
                return artist;
        }

        return readArtistFromAudioFormatReader(file, formatManager);
    }
}
