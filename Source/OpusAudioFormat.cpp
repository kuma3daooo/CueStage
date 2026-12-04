#include "OpusAudioFormat.h"
#include "Utf8Text.h"

#include <cstdio>
#include <vector>

extern "C"
{
#include <opusfile.h>
}

namespace
{
    juce::String opusErrorName(int errorCode)
    {
        switch (errorCode)
        {
            case 0: return "OK";
            case OP_FALSE: return "OP_FALSE";
            case OP_EOF: return "OP_EOF";
            case OP_HOLE: return "OP_HOLE";
            case OP_EREAD: return "OP_EREAD";
            case OP_EFAULT: return "OP_EFAULT";
            case OP_EIMPL: return "OP_EIMPL";
            case OP_EINVAL: return "OP_EINVAL";
            case OP_ENOTFORMAT: return "OP_ENOTFORMAT";
            case OP_EBADHEADER: return "OP_EBADHEADER";
            case OP_EVERSION: return "OP_EVERSION";
            case OP_ENOTAUDIO: return "OP_ENOTAUDIO";
            case OP_EBADPACKET: return "OP_EBADPACKET";
            case OP_EBADLINK: return "OP_EBADLINK";
            case OP_ENOSEEK: return "OP_ENOSEEK";
            case OP_EBADTIMESTAMP: return "OP_EBADTIMESTAMP";
            default: return "unknown";
        }
    }

    class OpusAudioFormatReader : public juce::AudioFormatReader
    {
    public:
        explicit OpusAudioFormatReader(juce::InputStream* sourceStream)
            : juce::AudioFormatReader(sourceStream, "Opus")
        {
            openFromInputStream();
        }

        ~OpusAudioFormatReader() override
        {
            if (opusFile != nullptr)
                op_free(opusFile);
        }

        bool isValid() const
        {
            return opusFile != nullptr;
        }

        bool readSamples(int* const* destSamples, int numDestChannels, int startOffsetInDestBuffer,
                         juce::int64 startSampleInFile, int numSamples) override
        {
            if (opusFile == nullptr)
                return false;

            clearSamplesBeyondAvailableLength(destSamples, numDestChannels, startOffsetInDestBuffer,
                                               startSampleInFile, numSamples, lengthInSamples);

            if (numSamples <= 0 || destSamples == nullptr)
                return true;

            if (startSampleInFile != nextSampleToDeliver)
            {
                auto seekResult = op_pcm_seek(opusFile, (ogg_int64_t) startSampleInFile);
                if (seekResult != 0)
                {
                    juce::Logger::writeToLog(
                        utf8Text("OpusAudioFormatReader::readSamples: シークに失敗しました。")
                        + " seekResult=" + juce::String(seekResult)
                        + ", errorName=" + opusErrorName(seekResult)
                        + ", startSampleInFile=" + juce::String(startSampleInFile)
                        + ", filePath=" + describeSource());
                    return false;
                }

                nextSampleToDeliver = startSampleInFile;
            }

            constexpr int maxFramesPerRead = 5760;
            std::vector<opus_int16> interleaved((size_t) maxFramesPerRead * (size_t) numChannels);

            while (numSamples > 0)
            {
                auto framesWanted = juce::jmin(numSamples, maxFramesPerRead);
                auto bufferValueCount = framesWanted * (int) numChannels;
                int linkIndex = -1;
                auto framesRead = op_read(opusFile, interleaved.data(), bufferValueCount, &linkIndex);

                if (framesRead == OP_HOLE)
                {
                    juce::Logger::writeToLog(
                        utf8Text("OpusAudioFormatReader::readSamples: パケット欠損を飛ばして続行します。")
                        + " nextSample=" + juce::String(nextSampleToDeliver)
                        + ", filePath=" + describeSource());
                    continue;
                }

                if (framesRead < 0)
                {
                    juce::Logger::writeToLog(
                        utf8Text("OpusAudioFormatReader::readSamples: デコードに失敗しました。")
                        + " framesRead=" + juce::String(framesRead)
                        + ", errorName=" + opusErrorName(framesRead)
                        + ", nextSample=" + juce::String(nextSampleToDeliver)
                        + ", filePath=" + describeSource());
                    return false;
                }

                if (framesRead == 0)
                    break;

                if (linkIndex >= 0)
                {
                    auto* linkHead = op_head(opusFile, linkIndex);
                    if (linkHead != nullptr && linkHead->channel_count != (int) numChannels)
                    {
                        juce::Logger::writeToLog(
                            utf8Text("OpusAudioFormatReader::readSamples: リンクのチャンネル数が一致しません。")
                            + " linkIndex=" + juce::String(linkIndex)
                            + ", linkChannels=" + juce::String(linkHead->channel_count)
                            + ", numChannels=" + juce::String((int) numChannels)
                            + ", filePath=" + describeSource());
                        return false;
                    }
                }

                copyInterleavedFrames(destSamples, startOffsetInDestBuffer, numDestChannels,
                                       interleaved.data(), (int) numChannels, framesRead);

                startOffsetInDestBuffer += framesRead;
                nextSampleToDeliver += framesRead;
                numSamples -= framesRead;
            }

            if (numSamples > 0)
            {
                for (int channel = 0; channel < numDestChannels; ++channel)
                    if (destSamples[channel] != nullptr)
                        juce::zeromem(destSamples[channel] + startOffsetInDestBuffer,
                                      (size_t) numSamples * sizeof(int));
            }

            return true;
        }

    private:
        void openFromInputStream()
        {
            if (input == nullptr)
            {
                juce::Logger::writeToLog(utf8Text("OpusAudioFormatReader::openFromInputStream: 入力ストリームがありません。"));
                return;
            }

            OpusFileCallbacks callbacks {};
            callbacks.read = [](void* source, unsigned char* destination, int numBytes) -> int
            {
                return static_cast<OpusAudioFormatReader*>(source)->readFromStream(destination, numBytes);
            };
            callbacks.seek = [](void* source, opus_int64 offset, int whence) -> int
            {
                return static_cast<OpusAudioFormatReader*>(source)->seekStream(offset, whence);
            };
            callbacks.tell = [](void* source) -> opus_int64
            {
                return static_cast<OpusAudioFormatReader*>(source)->tellStream();
            };
            callbacks.close = nullptr;

            int errorCode = 0;
            opusFile = op_open_callbacks(this, &callbacks, nullptr, 0, &errorCode);

            if (opusFile == nullptr)
            {
                juce::Logger::writeToLog(
                    utf8Text("OpusAudioFormatReader::openFromInputStream: Opusファイルを開けませんでした。")
                    + " errorCode=" + juce::String(errorCode)
                    + ", errorName=" + opusErrorName(errorCode)
                    + ", filePath=" + describeSource());
                return;
            }

            if (op_seekable(opusFile) == 0)
            {
                juce::Logger::writeToLog(
                    utf8Text("OpusAudioFormatReader::openFromInputStream: シークできないOpusストリームです。")
                    + " filePath=" + describeSource());
                op_free(opusFile);
                opusFile = nullptr;
                return;
            }

            auto* head = op_head(opusFile, -1);
            auto totalSamples = op_pcm_total(opusFile, -1);

            if (head == nullptr || head->channel_count <= 0 || head->channel_count > 8 || totalSamples < 0)
            {
                juce::Logger::writeToLog(
                    utf8Text("OpusAudioFormatReader::openFromInputStream: Opusヘッダが不正です。")
                    + " channelCount=" + juce::String(head != nullptr ? head->channel_count : -1)
                    + ", totalSamples=" + juce::String((juce::int64) totalSamples)
                    + ", filePath=" + describeSource());
                op_free(opusFile);
                opusFile = nullptr;
                return;
            }

            // op_read が返す PCM は常に 48 kHz。入力レートで再生すると速度が変わる。
            sampleRate = 48000.0;
            numChannels = (unsigned int) head->channel_count;
            bitsPerSample = 16;
            usesFloatingPointData = false;
            lengthInSamples = (juce::int64) totalSamples;

            if (const auto* tags = op_tags(opusFile, -1))
            {
                auto collectTag = [tags](const char* tagName)
                {
                    juce::StringArray values;
                    auto count = opus_tags_query_count(tags, tagName);

                    for (int index = 0; index < count; ++index)
                    {
                        if (const auto* rawValue = opus_tags_query(tags, tagName, index))
                        {
                            auto trimmed = juce::String::fromUTF8(rawValue).trim();
                            if (trimmed.isNotEmpty())
                                values.addIfNotAlreadyThere(trimmed);
                        }
                    }

                    return values.joinIntoString(", ");
                };

                if (auto artist = collectTag("ARTIST"); artist.isNotEmpty())
                    metadataValues.set("artist", artist);

                if (auto albumArtist = collectTag("ALBUMARTIST"); albumArtist.isNotEmpty())
                    metadataValues.set("albumArtist", albumArtist);
            }
        }

        int readFromStream(unsigned char* destination, int numBytes) const
        {
            if (input == nullptr || destination == nullptr || numBytes <= 0)
                return 0;

            auto bytesRead = input->read(destination, (size_t) numBytes);
            if (bytesRead < 0)
                return -1;

            return (int) bytesRead;
        }

        int seekStream(opus_int64 offset, int whence) const
        {
            if (input == nullptr)
                return -1;

            juce::int64 newPosition = 0;

            if (whence == SEEK_SET)
                newPosition = (juce::int64) offset;
            else if (whence == SEEK_CUR)
                newPosition = input->getPosition() + (juce::int64) offset;
            else if (whence == SEEK_END)
                newPosition = input->getTotalLength() + (juce::int64) offset;
            else
                return -1;

            if (newPosition < 0)
                return -1;

            return input->setPosition(newPosition) ? 0 : -1;
        }

        opus_int64 tellStream() const
        {
            if (input == nullptr)
                return -1;

            return (opus_int64) input->getPosition();
        }

        juce::String describeSource() const
        {
            if (auto* fileStream = dynamic_cast<juce::FileInputStream*>(input))
                return fileStream->getFile().getFullPathName();

            return utf8Text("(非ファイルストリーム)");
        }

        static void copyInterleavedFrames(int* const* destSamples, int startOffsetInDestBuffer, int numDestChannels,
                                           const opus_int16* interleavedSource, int numSourceChannels, int numFrames)
        {
            for (int channel = 0; channel < numDestChannels; ++channel)
            {
                auto* destination = destSamples[channel];

                if (destination == nullptr)
                    continue;

                if (channel < numSourceChannels)
                {
                    for (int frame = 0; frame < numFrames; ++frame)
                    {
                        auto sample = interleavedSource[(size_t) frame * (size_t) numSourceChannels + (size_t) channel];
                        destination[startOffsetInDestBuffer + frame] = ((int) sample) << 16;
                    }
                }
                else
                {
                    juce::zeromem(destination + startOffsetInDestBuffer, (size_t) numFrames * sizeof(int));
                }
            }
        }

        OggOpusFile* opusFile = nullptr;
        juce::int64 nextSampleToDeliver = 0;
    };
}

OpusAudioFormat::OpusAudioFormat()
    : juce::AudioFormat(juce::StringRef("Opus"), juce::StringRef(".opus"))
{
}

OpusAudioFormat::~OpusAudioFormat() = default;

juce::Array<int> OpusAudioFormat::getPossibleSampleRates()
{
    return { 48000 };
}

juce::Array<int> OpusAudioFormat::getPossibleBitDepths()
{
    return { 16 };
}

bool OpusAudioFormat::canDoStereo() { return true; }
bool OpusAudioFormat::canDoMono() { return true; }
bool OpusAudioFormat::isCompressed() { return true; }

juce::AudioFormatReader* OpusAudioFormat::createReaderFor(juce::InputStream* sourceStream,
                                                           bool deleteStreamIfOpeningFails)
{
    if (sourceStream == nullptr)
        return nullptr;

    auto reader = std::make_unique<OpusAudioFormatReader>(sourceStream);

    if (reader->isValid())
        return reader.release();

    if (!deleteStreamIfOpeningFails)
        reader->input = nullptr;

    return nullptr;
}

std::unique_ptr<juce::AudioFormatWriter> OpusAudioFormat::createWriterFor(
    std::unique_ptr<juce::OutputStream>&, const juce::AudioFormatWriterOptions&)
{
    return nullptr;
}
