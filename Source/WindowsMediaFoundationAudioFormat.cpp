#include "WindowsMediaFoundationAudioFormat.h"
#include "Utf8Text.h"

#if JUCE_WINDOWS

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <propvarutil.h>
#include <vector>

namespace
{
    // juce::ComSmartPtr?JUCE??????????????????????????????
    // (JuceHeader.h????????)??????????????COM??????????????
    template <typename ComInterface>
    class LocalComPtr
    {
    public:
        LocalComPtr() noexcept = default;
        LocalComPtr(const LocalComPtr&) = delete;
        LocalComPtr& operator=(const LocalComPtr&) = delete;

        ~LocalComPtr() { reset(); }

        ComInterface* get() const noexcept { return pointer; }
        ComInterface* operator->() const noexcept { return pointer; }
        operator ComInterface*() const noexcept { return pointer; }

        // ???????????????????????????????????????
        ComInterface** resetAndGetPointerAddress()
        {
            reset();
            return &pointer;
        }

        bool operator==(std::nullptr_t) const noexcept { return pointer == nullptr; }
        bool operator!=(std::nullptr_t) const noexcept { return pointer != nullptr; }

    private:
        void reset()
        {
            if (pointer != nullptr)
            {
                pointer->Release();
                pointer = nullptr;
            }
        }

        ComInterface* pointer = nullptr;
    };

    // Media Foundation????????????COM???????????
    // ?????????????????????Media Foundation????
    // ????????????????CoInitializeEx??????
    // ????????????CoUninitialize???????????
    // (JUCE????????????AudioTransportSource?????????????
    //  ??????????????????AudioFormat?????????????)
    void ensureComInitializedForCurrentThread()
    {
        struct ThreadComInitializer
        {
            ThreadComInitializer()
            {
                hresult = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            }

            ~ThreadComInitializer()
            {
                if (SUCCEEDED(hresult))
                    ::CoUninitialize();
            }

            HRESULT hresult = S_FALSE;
        };

        thread_local ThreadComInitializer threadComInitializer;
        juce::ignoreUnused(threadComInitializer);
    }

    // MFStartup/MFShutdown??????????????????1???????????????
    // WindowsMediaFoundationAudioFormat??????????????????????
    juce::CriticalSection& getMediaFoundationLock()
    {
        static juce::CriticalSection lock;
        return lock;
    }

    int& getMediaFoundationRefCount()
    {
        static int refCount = 0;
        return refCount;
    }

    void addMediaFoundationReference()
    {
        const juce::ScopedLock lock(getMediaFoundationLock());

        if (getMediaFoundationRefCount() == 0)
        {
            auto hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);

            if (FAILED(hr))
            {
                juce::Logger::writeToLog(
                    utf8Text("WindowsMediaFoundationAudioFormat: MFStartup????????")
                    + " hresult=0x" + juce::String::toHexString((int) hr));
            }
        }

        ++getMediaFoundationRefCount();
    }

    void removeMediaFoundationReference()
    {
        const juce::ScopedLock lock(getMediaFoundationLock());

        if (--getMediaFoundationRefCount() == 0)
            MFShutdown();
    }
}

//==============================================================================
// Media Foundation?????????????????????????????????
// ???PCM(int)???????????????????????????????????
class WindowsMediaFoundationAudioFormatReader : public juce::AudioFormatReader
{
public:
    explicit WindowsMediaFoundationAudioFormatReader(const juce::File& fileToRead)
        : juce::AudioFormatReader(nullptr, "Windows Media Foundation")
    {
        ensureComInitializedForCurrentThread();

        auto filePathString = fileToRead.getFullPathName();

        LocalComPtr<IMFAttributes> readerAttributes;
        auto hr = MFCreateAttributes(readerAttributes.resetAndGetPointerAddress(), 1);

        if (SUCCEEDED(hr))
            hr = readerAttributes->SetUINT32(MF_LOW_LATENCY, TRUE);

        if (SUCCEEDED(hr))
        {
            hr = MFCreateSourceReaderFromURL(filePathString.toWideCharPointer(),
                                              readerAttributes,
                                              sourceReader.resetAndGetPointerAddress());
        }

        if (FAILED(hr))
        {
            logFailure("MFCreateSourceReaderFromURL", hr, fileToRead);
            return;
        }

        // ????????????????????????????????
        sourceReader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
        sourceReader->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);

        LocalComPtr<IMFMediaType> requestedType;
        hr = MFCreateMediaType(requestedType.resetAndGetPointerAddress());

        if (SUCCEEDED(hr))
            hr = requestedType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);

        if (SUCCEEDED(hr))
            hr = requestedType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);

        if (SUCCEEDED(hr))
            hr = sourceReader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, requestedType);

        LocalComPtr<IMFMediaType> negotiatedType;

        if (SUCCEEDED(hr))
            hr = sourceReader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, negotiatedType.resetAndGetPointerAddress());

        if (FAILED(hr))
        {
            logFailure("SetCurrentMediaType/GetCurrentMediaType", hr, fileToRead);
            return;
        }

        UINT32 sampleRateFromFile = 0;
        UINT32 numChannelsFromFile = 0;
        UINT32 bitsPerSampleFromFile = 0;

        negotiatedType->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sampleRateFromFile);
        negotiatedType->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &numChannelsFromFile);
        negotiatedType->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bitsPerSampleFromFile);

        if (sampleRateFromFile == 0 || numChannelsFromFile == 0 || bitsPerSampleFromFile == 0)
        {
            juce::Logger::writeToLog(
                utf8Text("WindowsMediaFoundationAudioFormatReader: ???????????????????")
                + " filePath=" + fileToRead.getFullPathName());
            return;
        }

        sampleRate = sampleRateFromFile;
        numChannels = numChannelsFromFile;
        bitsPerSample = bitsPerSampleFromFile;
        usesFloatingPointData = false;

        sourceBitsPerSample = (int) bitsPerSampleFromFile;
        sourceBytesPerSample = (sourceBitsPerSample + 7) / 8;

        LONGLONG durationIn100ns = 0;
        PROPVARIANT durationVar;
        PropVariantInit(&durationVar);

        if (SUCCEEDED(sourceReader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &durationVar)))
            durationIn100ns = durationVar.hVal.QuadPart;

        PropVariantClear(&durationVar);

        lengthInSamples = (juce::int64) ((double) durationIn100ns * sampleRate / 10000000.0);
        initialisedSuccessfully = true;
    }

    ~WindowsMediaFoundationAudioFormatReader() override = default;

    bool isValid() const { return initialisedSuccessfully; }

    bool readSamples(int* const* destSamples, int numDestChannels, int startOffsetInDestBuffer,
                      juce::int64 startSampleInFile, int numSamples) override
    {
        if (!isValid())
            return false;

        clearSamplesBeyondAvailableLength(destSamples, numDestChannels, startOffsetInDestBuffer,
                                           startSampleInFile, numSamples, lengthInSamples);

        if (numSamples <= 0)
            return true;

        if (startSampleInFile != nextSampleToDeliver)
            seekTo(startSampleInFile);

        while (numSamples > 0)
        {
            if (pendingSamples.empty())
            {
                if (!decodeNextBlock())
                    break; // ????????????
            }

            auto numAvailableFrames = (int) (pendingSamples.size() / (size_t) numChannels);
            auto numFramesToCopy = juce::jmin(numSamples, numAvailableFrames);

            copyInterleavedFramesToDest(destSamples, startOffsetInDestBuffer, numDestChannels,
                                        pendingSamples.data(), (int) numChannels, numFramesToCopy);

            pendingSamples.erase(pendingSamples.begin(),
                                  pendingSamples.begin() + (std::ptrdiff_t) ((size_t) numFramesToCopy * (size_t) numChannels));

            startOffsetInDestBuffer += numFramesToCopy;
            nextSampleToDeliver += numFramesToCopy;
            numSamples -= numFramesToCopy;
        }

        if (numSamples > 0)
        {
            // ???????????????????
            for (int channel = 0; channel < numDestChannels; ++channel)
                if (destSamples[channel] != nullptr)
                    juce::zeromem(destSamples[channel] + startOffsetInDestBuffer, (size_t) numSamples * sizeof(int));
        }

        return true;
    }

private:
    void logFailure(const char* whatFailed, HRESULT hr, const juce::File& file) const
    {
        juce::Logger::writeToLog(
            utf8Text("WindowsMediaFoundationAudioFormatReader: ???????????")
            + " step=" + juce::String(whatFailed)
            + ", hresult=0x" + juce::String::toHexString((int) hr)
            + ", filePath=" + file.getFullPathName());
    }

    void seekTo(juce::int64 targetSample)
    {
        pendingSamples.clear();

        PROPVARIANT positionVar;
        PropVariantInit(&positionVar);
        positionVar.vt = VT_I8;
        positionVar.hVal.QuadPart = (LONGLONG) ((double) targetSample * 10000000.0 / sampleRate);

        sourceReader->SetCurrentPosition(GUID_NULL, positionVar);
        PropVariantClear(&positionVar);

        nextSampleToDeliver = targetSample;
        skipToExactPositionOnNextBlock = true;
    }

    // ?????????1?????????????pendingSamples?????????
    // ??????????????false????
    bool decodeNextBlock()
    {
        DWORD streamFlags = 0;
        LONGLONG timestampIn100ns = 0;
        LocalComPtr<IMFSample> sample;

        auto hr = sourceReader->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr,
                                            &streamFlags, &timestampIn100ns, sample.resetAndGetPointerAddress());

        if (FAILED(hr) || (streamFlags & MF_SOURCE_READERF_ENDOFSTREAM) != 0 || sample == nullptr)
            return false;

        LocalComPtr<IMFMediaBuffer> mediaBuffer;
        hr = sample->ConvertToContiguousBuffer(mediaBuffer.resetAndGetPointerAddress());

        if (FAILED(hr))
            return false;

        BYTE* rawData = nullptr;
        DWORD rawDataLength = 0;
        hr = mediaBuffer->Lock(&rawData, nullptr, &rawDataLength);

        if (FAILED(hr))
            return false;

        auto bytesPerFrame = (size_t) sourceBytesPerSample * (size_t) numChannels;
        auto numFramesInBuffer = bytesPerFrame > 0 ? (size_t) rawDataLength / bytesPerFrame : (size_t) 0;

        std::vector<int> decodedFrames(numFramesInBuffer * (size_t) numChannels);
        convertRawBytesToFullRangeInt(rawData, decodedFrames.data(), numFramesInBuffer);

        mediaBuffer->Unlock();

        size_t numFramesToSkip = 0;

        if (skipToExactPositionOnNextBlock)
        {
            skipToExactPositionOnNextBlock = false;

            auto bufferStartSample = (juce::int64) ((double) timestampIn100ns * sampleRate / 10000000.0);
            auto samplesToSkip = nextSampleToDeliver - bufferStartSample;

            if (samplesToSkip > 0)
                numFramesToSkip = juce::jmin((size_t) samplesToSkip, numFramesInBuffer);
        }

        pendingSamples.insert(pendingSamples.end(),
                              decodedFrames.begin() + (std::ptrdiff_t) (numFramesToSkip * (size_t) numChannels),
                              decodedFrames.end());

        return true;
    }

    // Media Foundation????PCM??????JUCE???(???32bit??)?????
    void convertRawBytesToFullRangeInt(const BYTE* rawData, int* dest, size_t numFrames) const
    {
        auto numTotalSamples = numFrames * (size_t) numChannels;

        switch (sourceBitsPerSample)
        {
            case 8:
                for (size_t i = 0; i < numTotalSamples; ++i)
                    dest[i] = (((int) rawData[i]) - 128) << 24;
                break;

            case 16:
            {
                auto* source16 = reinterpret_cast<const juce::int16*>(rawData);
                for (size_t i = 0; i < numTotalSamples; ++i)
                    dest[i] = ((int) source16[i]) << 16;
                break;
            }

            case 24:
                for (size_t i = 0; i < numTotalSamples; ++i)
                {
                    auto byteIndex = i * 3;
                    dest[i] = (int) ((juce::uint32) rawData[byteIndex] << 8
                                      | (juce::uint32) rawData[byteIndex + 1] << 16
                                      | (juce::uint32) rawData[byteIndex + 2] << 24);
                }
                break;

            case 32:
            {
                auto* source32 = reinterpret_cast<const juce::int32*>(rawData);
                for (size_t i = 0; i < numTotalSamples; ++i)
                    dest[i] = source32[i];
                break;
            }

            default:
                juce::zeromem(dest, numTotalSamples * sizeof(int));
                break;
        }
    }

    static void copyInterleavedFramesToDest(int* const* destSamples, int startOffsetInDestBuffer, int numDestChannels,
                                            const int* interleavedSource, int numSourceChannels, int numFrames)
    {
        for (int channel = 0; channel < numDestChannels; ++channel)
        {
            auto* dest = destSamples[channel];

            if (dest == nullptr)
                continue;

            if (channel < numSourceChannels)
            {
                for (int frame = 0; frame < numFrames; ++frame)
                    dest[startOffsetInDestBuffer + frame] = interleavedSource[(size_t) frame * (size_t) numSourceChannels + (size_t) channel];
            }
            else
            {
                juce::zeromem(dest + startOffsetInDestBuffer, (size_t) numFrames * sizeof(int));
            }
        }
    }

    LocalComPtr<IMFSourceReader> sourceReader;
    std::vector<int> pendingSamples; // ????????????????????????????
    juce::int64 nextSampleToDeliver = 0;
    bool skipToExactPositionOnNextBlock = false;
    int sourceBitsPerSample = 16;
    int sourceBytesPerSample = 2;
    bool initialisedSuccessfully = false;
};

//==============================================================================
WindowsMediaFoundationAudioFormat::WindowsMediaFoundationAudioFormat()
    : juce::AudioFormat(juce::StringRef("Windows Media Foundation"), juce::StringRef(".m4a .mp4 .aac .m4b"))
{
    addMediaFoundationReference();
}

WindowsMediaFoundationAudioFormat::~WindowsMediaFoundationAudioFormat()
{
    removeMediaFoundationReference();
}

juce::Array<int> WindowsMediaFoundationAudioFormat::getPossibleSampleRates()
{
    return { 44100, 48000, 88200, 96000, 176400, 192000 };
}

juce::Array<int> WindowsMediaFoundationAudioFormat::getPossibleBitDepths()
{
    return { 16 };
}

bool WindowsMediaFoundationAudioFormat::canDoStereo() { return true; }
bool WindowsMediaFoundationAudioFormat::canDoMono() { return true; }
bool WindowsMediaFoundationAudioFormat::isCompressed() { return true; }

juce::AudioFormatReader* WindowsMediaFoundationAudioFormat::createReaderFor(juce::InputStream* sourceStream,
                                                                             bool deleteStreamIfOpeningFails)
{
    // Media Foundation???????(URL)??????????????????
    // ???????????FileInputStream?????????
    auto* fileInputStream = dynamic_cast<juce::FileInputStream*>(sourceStream);

    if (fileInputStream == nullptr)
    {
        if (deleteStreamIfOpeningFails)
            delete sourceStream;

        return nullptr;
    }

    auto file = fileInputStream->getFile();
    auto reader = std::make_unique<WindowsMediaFoundationAudioFormatReader>(file);

    if (!reader->isValid())
    {
        if (deleteStreamIfOpeningFails)
            delete sourceStream;

        return nullptr;
    }

    // ??????????????????????????????????
    delete sourceStream;
    return reader.release();
}

std::unique_ptr<juce::AudioFormatWriter> WindowsMediaFoundationAudioFormat::createWriterFor(
    std::unique_ptr<juce::OutputStream>&, const juce::AudioFormatWriterOptions&)
{
    // ???????????(?????)??????????????????
    return nullptr;
}

#endif
