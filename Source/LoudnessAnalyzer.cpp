#include "LoudnessAnalyzer.h"
#include "OpusAudioFormat.h"
#include "Utf8Text.h"
#include "WindowsMediaFoundationAudioFormat.h"

#include <array>
#include <cmath>
#include <vector>

namespace
{
    constexpr double kWeightingOffsetDb = -0.691;
    constexpr double absoluteGateLufs = -70.0;
    constexpr double relativeGateOffsetLu = -10.0;
    constexpr double silenceLinearThreshold = 1.0e-7; // 約 -140 dBFS
    constexpr double silencePowerThreshold = 1.0e-12; // 約 -120 dB
    constexpr int maxDiskCacheEntries = 2000;

    // Direct Form II Transposed による倍精度2次IIRフィルタ(Biquad)
    struct DoubleBiquad
    {
        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
        double z1 = 0.0;
        double z2 = 0.0;

        void reset() noexcept
        {
            z1 = 0.0;
            z2 = 0.0;
        }

        double processSample(double x) noexcept
        {
            auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // ITU-R BS.1770-4 K-weighting 2段フィルタ(任意サンプルレート対応)
    class KWeightingFilter
    {
    public:
        void prepare(double sampleRate)
        {
            stage1.reset();
            stage2.reset();

            if (sampleRate <= 0.0)
                return;

            // Stage 1: 頭部音響モデルを近似する高域シェルフ (+4 dB @ ~1682 Hz)
            constexpr double f0Shelf = 1681.974450955533;
            constexpr double gShelfDb = 3.999843853973347;
            constexpr double qShelf = 0.7071752369554196;

            if (sampleRate > f0Shelf * 2.1)
            {
                auto k = std::tan(juce::MathConstants<double>::pi * f0Shelf / sampleRate);
                auto vh = std::pow(10.0, gShelfDb / 20.0);
                auto vb = std::pow(vh, 0.4996667741545416);
                auto a0 = 1.0 + k / qShelf + k * k;

                stage1.b0 = (vh + vb * k / qShelf + k * k) / a0;
                stage1.b1 = 2.0 * (k * k - vh) / a0;
                stage1.b2 = (vh - vb * k / qShelf + k * k) / a0;
                stage1.a1 = 2.0 * (k * k - 1.0) / a0;
                stage1.a2 = (1.0 - k / qShelf + k * k) / a0;
            }
            else
            {
                stage1 = {};
            }

            // Stage 2: RLB ハイパスフィルタ (~38.14 Hz)
            constexpr double f0HighPass = 38.13547087602444;
            constexpr double qHighPass = 0.5003270373238773;

            if (sampleRate > f0HighPass * 2.1)
            {
                auto k = std::tan(juce::MathConstants<double>::pi * f0HighPass / sampleRate);
                auto a0 = 1.0 + k / qHighPass + k * k;

                // ITU-R BS.1770-4 仕様通り b = [1, -2, 1] を使用
                stage2.b0 = 1.0;
                stage2.b1 = -2.0;
                stage2.b2 = 1.0;
                stage2.a1 = 2.0 * (k * k - 1.0) / a0;
                stage2.a2 = (1.0 - k / qHighPass + k * k) / a0;
            }
            else
            {
                stage2 = {};
            }
        }

        double processSample(double x) noexcept
        {
            return stage2.processSample(stage1.processSample(x));
        }

    private:
        DoubleBiquad stage1;
        DoubleBiquad stage2;
    };

    double channelWeightForIndex(int channelIndex, int numChannels) noexcept
    {
        if (numChannels <= 3)
            return 1.0;

        if (numChannels == 4)
            return (channelIndex >= 2) ? 1.4125375446227544 : 1.0;

        if (numChannels == 5)
            return (channelIndex >= 3) ? 1.4125375446227544 : 1.0;

        // 5.1ch 以上: L(0), R(1), C(2), LFE(3)=0, Ls(4)=+1.5dB, Rs(5)=+1.5dB
        if (channelIndex == 3)
            return 0.0;
        if (channelIndex == 4 || channelIndex == 5)
            return 1.4125375446227544;

        return 1.0;
    }

    // ストリーミングでオーディオブロックを受け取り BS.1770-4 Integrated Loudness を算出するアキュムレータ
    class LoudnessAccumulator
    {
    public:
        void prepare(int channels, double sampleRate)
        {
            numChannels = juce::jmax(1, channels);
            subBlockSize = juce::jmax(1, juce::roundToInt(sampleRate * 0.1)); // 100ms ステップ (400ms窓・75%オーバーラップ)

            filters.resize(static_cast<size_t>(numChannels));
            weights.resize(static_cast<size_t>(numChannels));
            currentSubBlockEnergy.assign(static_cast<size_t>(numChannels), 0.0);
            totalWeightedEnergy = 0.0;
            totalSamplesProcessed = 0;
            samplesInCurrentSubBlock = 0;
            subBlockRingCount = 0;
            subBlockRingWriteIndex = 0;
            subBlockWeightedMeanSquares.fill(0.0);
            blockWeightedPowers.clear();
            peakLinear = 0.0;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                filters[static_cast<size_t>(ch)].prepare(sampleRate);
                weights[static_cast<size_t>(ch)] = channelWeightForIndex(ch, numChannels);
            }
        }

        void processBlock(const juce::AudioBuffer<float>& buffer, int numSamples)
        {
            auto channelsToProcess = juce::jmin(numChannels, buffer.getNumChannels());

            for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
            {
                double frameWeightedSquare = 0.0;

                for (int ch = 0; ch < channelsToProcess; ++ch)
                {
                    auto raw = static_cast<double>(buffer.getSample(ch, sampleIndex));
                    auto absRaw = std::abs(raw);
                    if (absRaw > peakLinear)
                        peakLinear = absRaw;

                    auto filtered = filters[static_cast<size_t>(ch)].processSample(raw);
                    auto sq = filtered * filtered;
                    currentSubBlockEnergy[static_cast<size_t>(ch)] += sq;
                    frameWeightedSquare += weights[static_cast<size_t>(ch)] * sq;
                }

                totalWeightedEnergy += frameWeightedSquare;
                ++totalSamplesProcessed;
                ++samplesInCurrentSubBlock;

                if (samplesInCurrentSubBlock >= subBlockSize)
                {
                    commitSubBlock();
                }
            }
        }

        LoudnessMeasurement finalize() const
        {
            LoudnessMeasurement result;

            if (totalSamplesProcessed <= 0)
                return result;

            result.valid = true;

            if (peakLinear <= silenceLinearThreshold)
            {
                result.isSilent = true;
                result.samplePeakDbfs = -120.0;
                result.integratedLufs = -70.0;
                return result;
            }

            result.samplePeakDbfs = 20.0 * std::log10(peakLinear);

            // 1. 絶対ゲート (-70 LUFS) を通過した 400ms ブロックを集計
            double absGateLinearThreshold = std::pow(10.0, (absoluteGateLufs - kWeightingOffsetDb) / 10.0);
            double sumAboveAbs = 0.0;
            size_t countAboveAbs = 0;

            for (double blockPower : blockWeightedPowers)
            {
                if (blockPower > absGateLinearThreshold)
                {
                    sumAboveAbs += blockPower;
                    ++countAboveAbs;
                }
            }

            if (countAboveAbs > 0)
            {
                auto meanAboveAbs = sumAboveAbs / static_cast<double>(countAboveAbs);
                auto relativeGateLufs = (kWeightingOffsetDb + 10.0 * std::log10(meanAboveAbs)) + relativeGateOffsetLu;
                auto relGateLinearThreshold = std::pow(10.0, (relativeGateLufs - kWeightingOffsetDb) / 10.0);

                double sumAboveRel = 0.0;
                size_t countAboveRel = 0;

                for (double blockPower : blockWeightedPowers)
                {
                    if (blockPower > absGateLinearThreshold && blockPower > relGateLinearThreshold)
                    {
                        sumAboveRel += blockPower;
                        ++countAboveRel;
                    }
                }

                if (countAboveRel > 0)
                {
                    auto gatedMean = sumAboveRel / static_cast<double>(countAboveRel);
                    result.integratedLufs = kWeightingOffsetDb + 10.0 * std::log10(gatedMean);
                    return result;
                }
            }

            // フォールバック: 400ms 未満の短い効果音や、全体が -70 LUFS 付近の微小音
            auto overallMeanPower = totalWeightedEnergy / static_cast<double>(totalSamplesProcessed);
            if (overallMeanPower <= silencePowerThreshold)
            {
                result.isSilent = true;
                result.integratedLufs = -70.0;
                return result;
            }

            result.integratedLufs = kWeightingOffsetDb + 10.0 * std::log10(overallMeanPower);
            return result;
        }

    private:
        void commitSubBlock()
        {
            double weightedSubBlockMeanSquare = 0.0;
            auto invSize = 1.0 / static_cast<double>(samplesInCurrentSubBlock);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                weightedSubBlockMeanSquare += weights[static_cast<size_t>(ch)]
                    * (currentSubBlockEnergy[static_cast<size_t>(ch)] * invSize);
                currentSubBlockEnergy[static_cast<size_t>(ch)] = 0.0;
            }

            samplesInCurrentSubBlock = 0;

            subBlockWeightedMeanSquares[static_cast<size_t>(subBlockRingWriteIndex)] = weightedSubBlockMeanSquare;
            subBlockRingWriteIndex = (subBlockRingWriteIndex + 1) % 4;
            if (subBlockRingCount < 4)
                ++subBlockRingCount;

            if (subBlockRingCount == 4)
            {
                double blockPower = 0.25 * (subBlockWeightedMeanSquares[0]
                                          + subBlockWeightedMeanSquares[1]
                                          + subBlockWeightedMeanSquares[2]
                                          + subBlockWeightedMeanSquares[3]);
                blockWeightedPowers.push_back(blockPower);
            }
        }

        int numChannels = 2;
        int subBlockSize = 4800;
        std::vector<KWeightingFilter> filters;
        std::vector<double> weights;
        std::vector<double> currentSubBlockEnergy;
        double totalWeightedEnergy = 0.0;
        juce::int64 totalSamplesProcessed = 0;
        int samplesInCurrentSubBlock = 0;

        std::array<double, 4> subBlockWeightedMeanSquares { 0.0, 0.0, 0.0, 0.0 };
        int subBlockRingCount = 0;
        int subBlockRingWriteIndex = 0;
        std::vector<double> blockWeightedPowers;

        double peakLinear = 0.0;
    };
}

namespace LoudnessAnalyzer
{
    LoudnessMeasurement measureBuffer(const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        if (buffer.getNumChannels() <= 0 || buffer.getNumSamples() <= 0 || sampleRate <= 0.0)
            return {};

        LoudnessAccumulator accumulator;
        accumulator.prepare(buffer.getNumChannels(), sampleRate);
        accumulator.processBlock(buffer, buffer.getNumSamples());
        return accumulator.finalize();
    }

    LoudnessMeasurement measureFile(const juce::File& file,
                                    juce::AudioFormatManager& formatManager,
                                    const std::atomic<bool>* shouldCancel)
    {
        if (!file.existsAsFile())
            return {};

        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
        if (reader == nullptr || reader->sampleRate <= 0.0 || reader->numChannels == 0 || reader->lengthInSamples <= 0)
        {
            juce::Logger::writeToLog(
                utf8Text("LoudnessAnalyzer::measureFile: オーディオファイルを読み込めませんでした。filePath=")
                + file.getFullPathName());
            return {};
        }

        // CueStage の再生出力は最大ステレオ2chのため、再生されるチャンネルと同一構成で測定する
        auto numChannels = juce::jlimit(1, 2, static_cast<int>(reader->numChannels));
        constexpr int blockSize = 16384;

        juce::AudioBuffer<float> readBuffer(numChannels, blockSize);
        LoudnessAccumulator accumulator;
        accumulator.prepare(numChannels, reader->sampleRate);

        juce::int64 samplePosition = 0;
        auto totalSamples = reader->lengthInSamples;

        while (samplePosition < totalSamples)
        {
            if (shouldCancel != nullptr && shouldCancel->load())
                return {};

            auto samplesToRead = static_cast<int>(juce::jmin(static_cast<juce::int64>(blockSize),
                                                             totalSamples - samplePosition));

            if (!reader->read(&readBuffer, 0, samplesToRead, samplePosition, true, numChannels > 1))
                break;

            accumulator.processBlock(readBuffer, samplesToRead);
            samplePosition += samplesToRead;
        }

        if (shouldCancel != nullptr && shouldCancel->load())
            return {};

        return accumulator.finalize();
    }

    NormalizationGainResult calculateNormalizationGain(const LoudnessMeasurement& measurement,
                                                       double targetLufs,
                                                       double peakCeilingDbfs)
    {
        NormalizationGainResult result;

        if (!measurement.valid || measurement.isSilent)
            return result;

        auto clampedTarget = juce::jlimit(minTargetLufs, maxTargetLufs, targetLufs);
        auto desiredGainDb = clampedTarget - measurement.integratedLufs;
        auto maxPeakSafeGainDb = peakCeilingDbfs - measurement.samplePeakDbfs;

        double appliedGainDb = desiredGainDb;
        if (appliedGainDb > maxPeakSafeGainDb)
        {
            appliedGainDb = maxPeakSafeGainDb;
            result.peakLimited = true;
        }

        appliedGainDb = juce::jlimit(minNormalizationGainDb, maxNormalizationGainDb, appliedGainDb);

        // -0.0 dB 表示を避けるための丸め補正
        if (std::abs(appliedGainDb) < 0.005)
            appliedGainDb = 0.0;

        result.gainDecibels = appliedGainDb;
        return result;
    }

    juce::String makeFileSignature(const juce::File& file)
    {
        if (!file.existsAsFile())
            return {};

        return file.getFullPathName()
            + "|" + juce::String(file.getLastModificationTime().toMilliseconds())
            + "|" + juce::String(file.getSize());
    }
}

//==============================================================================
LoudnessCache::LoudnessCache()
    : juce::Thread("CueStage Loudness Analyzer")
{
    workerFormatManager.registerBasicFormats();
    workerFormatManager.registerFormat(new OpusAudioFormat(), false);

#if JUCE_WINDOWS
    workerFormatManager.registerFormat(new WindowsMediaFoundationAudioFormat(), false);
#endif

    loadDiskCache();
    startThread(juce::Thread::Priority::low);
}

LoudnessCache::~LoudnessCache()
{
    cancelRequested.store(true);
    signalThreadShouldExit();
    wakeUpEvent.signal();
    stopThread(5000);

    bool shouldSave = false;
    {
        const juce::ScopedLock scopedLock(lock);
        shouldSave = diskCacheDirty;
    }

    if (shouldSave)
        saveDiskCache();
}

void LoudnessCache::requestAnalysis(const juce::File& file)
{
    if (!file.existsAsFile())
        return;

    auto signatureText = LoudnessAnalyzer::makeFileSignature(file);
    if (signatureText.isEmpty())
        return;

    std::string signature(signatureText.toRawUTF8());

    bool added = false;

    {
        const juce::ScopedLock scopedLock(lock);

        if (measurements.find(signature) != measurements.end())
            return;

        if (pendingSignatures.find(signature) != pendingSignatures.end())
            return;

        if (currentlyAnalyzingSignature == signature)
            return;

        pendingSignatures.insert(signature);
        pendingQueue.push_back({ file, signature });
        added = true;
    }

    if (added)
        wakeUpEvent.signal();
}

void LoudnessCache::requestAnalysis(const juce::Array<juce::File>& files)
{
    bool addedAny = false;

    {
        const juce::ScopedLock scopedLock(lock);

        for (const auto& file : files)
        {
            if (!file.existsAsFile())
                continue;

            auto signatureText = LoudnessAnalyzer::makeFileSignature(file);
            if (signatureText.isEmpty())
                continue;

            std::string signature(signatureText.toRawUTF8());

            if (measurements.find(signature) != measurements.end())
                continue;

            if (pendingSignatures.find(signature) != pendingSignatures.end())
                continue;

            if (currentlyAnalyzingSignature == signature)
                continue;

            pendingSignatures.insert(signature);
            pendingQueue.push_back({ file, signature });
            addedAny = true;
        }
    }

    if (addedAny)
        wakeUpEvent.signal();
}

bool LoudnessCache::getMeasurement(const juce::File& file, LoudnessMeasurement& outMeasurement) const
{
    auto signatureText = LoudnessAnalyzer::makeFileSignature(file);
    if (signatureText.isEmpty())
        return false;

    std::string signature(signatureText.toRawUTF8());

    const juce::ScopedLock scopedLock(lock);
    auto it = measurements.find(signature);
    if (it == measurements.end())
        return false;

    outMeasurement = it->second;
    return true;
}

bool LoudnessCache::isFilePending(const juce::File& file) const
{
    auto signatureText = LoudnessAnalyzer::makeFileSignature(file);
    if (signatureText.isEmpty())
        return false;

    std::string signature(signatureText.toRawUTF8());

    const juce::ScopedLock scopedLock(lock);
    return currentlyAnalyzingSignature == signature
        || pendingSignatures.find(signature) != pendingSignatures.end();
}

int LoudnessCache::getPendingCount() const
{
    const juce::ScopedLock scopedLock(lock);
    return static_cast<int>(pendingQueue.size()) + (currentlyAnalyzingSignature.empty() ? 0 : 1);
}

NormalizationGainResult LoudnessCache::computeEffectiveGain(const juce::File& file,
                                                            bool autoVolumeEnabled,
                                                            double targetLufs) const
{
    if (!autoVolumeEnabled || file == juce::File())
        return {};

    LoudnessMeasurement measurement;
    if (!getMeasurement(file, measurement))
        return {};

    return LoudnessAnalyzer::calculateNormalizationGain(measurement, targetLufs);
}

void LoudnessCache::run()
{
    while (!threadShouldExit())
    {
        PendingItem item;
        bool hasItem = false;

        {
            const juce::ScopedLock scopedLock(lock);
            if (!pendingQueue.empty())
            {
                item = std::move(pendingQueue.front());
                pendingQueue.pop_front();
                pendingSignatures.erase(item.signature);
                currentlyAnalyzingSignature = item.signature;
                hasItem = true;
            }
        }

        if (!hasItem)
        {
            // キューが空になったタイミングで未保存のキャッシュがあればディスクへ永続化する
            bool shouldSave = false;
            {
                const juce::ScopedLock scopedLock(lock);
                if (diskCacheDirty)
                {
                    shouldSave = true;
                    diskCacheDirty = false;
                }
            }

            if (shouldSave)
                saveDiskCache();

            wakeUpEvent.wait(500);
            continue;
        }

        auto measurement = LoudnessAnalyzer::measureFile(item.file, workerFormatManager, &cancelRequested);

        if (threadShouldExit() || cancelRequested.load())
            break;

        {
            const juce::ScopedLock scopedLock(lock);
            currentlyAnalyzingSignature.clear();
            measurements[item.signature] = measurement;
            if (measurement.valid)
                diskCacheDirty = true;
        }

        sendChangeMessage();
    }
}

juce::File LoudnessCache::getCacheFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("CueStage")
        .getChildFile("loudnessCache.json");
}

void LoudnessCache::loadDiskCache()
{
    auto file = getCacheFile();
    if (!file.existsAsFile())
        return;

    auto parsed = juce::JSON::parse(file);
    auto* rootObj = parsed.getDynamicObject();
    if (rootObj == nullptr)
        return;

    auto* entriesArray = rootObj->getProperty("entries").getArray();
    if (entriesArray == nullptr)
        return;

    const juce::ScopedLock scopedLock(lock);
    for (const auto& entryVar : *entriesArray)
    {
        auto* entryObj = entryVar.getDynamicObject();
        if (entryObj == nullptr)
            continue;

        auto signatureText = entryObj->getProperty("signature").toString();
        if (signatureText.isEmpty())
            continue;

        LoudnessMeasurement measurement;
        measurement.valid = static_cast<bool>(entryObj->getProperty("valid"));
        measurement.isSilent = static_cast<bool>(entryObj->getProperty("isSilent"));
        measurement.integratedLufs = static_cast<double>(entryObj->getProperty("integratedLufs"));
        measurement.samplePeakDbfs = static_cast<double>(entryObj->getProperty("samplePeakDbfs"));

        if (measurement.valid)
            measurements[std::string(signatureText.toRawUTF8())] = measurement;
    }
}

void LoudnessCache::saveDiskCache() const
{
    auto file = getCacheFile();
    auto parent = file.getParentDirectory();
    if (!parent.createDirectory())
        return;

    juce::Array<juce::var> entriesArray;

    {
        const juce::ScopedLock scopedLock(lock);
        int writtenCount = 0;

        for (const auto& pair : measurements)
        {
            if (!pair.second.valid)
                continue;

            if (writtenCount >= maxDiskCacheEntries)
                break;

            auto* entryObj = new juce::DynamicObject();
            entryObj->setProperty("signature", juce::String::fromUTF8(pair.first.c_str()));
            entryObj->setProperty("valid", pair.second.valid);
            entryObj->setProperty("isSilent", pair.second.isSilent);
            entryObj->setProperty("integratedLufs", pair.second.integratedLufs);
            entryObj->setProperty("samplePeakDbfs", pair.second.samplePeakDbfs);
            entriesArray.add(juce::var(entryObj));
            ++writtenCount;
        }
    }

    auto* rootObj = new juce::DynamicObject();
    rootObj->setProperty("formatVersion", 1);
    rootObj->setProperty("entries", entriesArray);

    auto jsonText = juce::JSON::toString(juce::var(rootObj), false);
    if (!file.replaceWithText(jsonText))
    {
        juce::Logger::writeToLog(
            utf8Text("LoudnessCache::saveDiskCache: ラウドネスキャッシュの保存に失敗しました。filePath=")
            + file.getFullPathName());
    }
}
