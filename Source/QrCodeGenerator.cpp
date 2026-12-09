#include "QrCodeGenerator.h"
#include <array>
#include <cstring>
#include <limits>

namespace
{
    struct VersionSpecM
    {
        int version;
        int totalCodewords;
        int eccPerBlock;
        int group1Blocks;
        int group1DataCodewords;
        int group2Blocks;
        int group2DataCodewords;
        int alignmentCount;
        int alignmentCoords[3];
    };

    // ISO/IEC 18004 Version 1〜10, Error Correction Level M
    constexpr VersionSpecM versionSpecsM[] = {
        { 1,  26, 10, 1, 16, 0,  0, 0, { 0,  0,  0 } },
        { 2,  44, 16, 1, 28, 0,  0, 2, { 6, 18,  0 } },
        { 3,  70, 26, 1, 44, 0,  0, 2, { 6, 22,  0 } },
        { 4, 100, 18, 2, 32, 0,  0, 2, { 6, 26,  0 } },
        { 5, 134, 24, 2, 43, 0,  0, 2, { 6, 30,  0 } },
        { 6, 172, 16, 4, 27, 0,  0, 2, { 6, 34,  0 } },
        { 7, 196, 18, 4, 31, 0,  0, 3, { 6, 22, 38 } },
        { 8, 242, 22, 2, 38, 2, 39, 3, { 6, 24, 42 } },
        { 9, 292, 22, 3, 36, 2, 37, 3, { 6, 26, 46 } },
        { 10, 346, 26, 4, 43, 1, 44, 3, { 6, 28, 50 } }
    };

    int totalDataCodewordsFor(const VersionSpecM& spec)
    {
        return spec.group1Blocks * spec.group1DataCodewords
             + spec.group2Blocks * spec.group2DataCodewords;
    }

    uint8_t gfMultiply(uint8_t a, uint8_t b)
    {
        uint8_t result = 0;
        for (int i = 0; i < 8; ++i)
        {
            if ((b & 1u) != 0)
                result ^= a;
            const bool highBit = (a & 0x80u) != 0;
            a = static_cast<uint8_t>(a << 1);
            if (highBit)
                a ^= 0x1Du;
            b = static_cast<uint8_t>(b >> 1);
        }
        return result;
    }

    std::vector<uint8_t> computeReedSolomonGenerator(int degree)
    {
        std::vector<uint8_t> poly(static_cast<size_t>(degree), 0);
        poly[static_cast<size_t>(degree - 1)] = 1;

        uint8_t root = 1;
        for (int i = 0; i < degree; ++i)
        {
            for (int j = 0; j < degree; ++j)
            {
                poly[static_cast<size_t>(j)] = gfMultiply(poly[static_cast<size_t>(j)], root);
                if (j + 1 < degree)
                    poly[static_cast<size_t>(j)] ^= poly[static_cast<size_t>(j + 1)];
            }
            root = gfMultiply(root, 0x02u);
        }

        return poly;
    }

    std::vector<uint8_t> computeReedSolomonRemainder(const uint8_t* data, int dataLen,
                                                     const std::vector<uint8_t>& generator)
    {
        const auto eccLen = static_cast<int>(generator.size());
        std::vector<uint8_t> remainder(static_cast<size_t>(eccLen), 0);

        for (int i = 0; i < dataLen; ++i)
        {
            const uint8_t factor = static_cast<uint8_t>(data[i] ^ remainder[0]);
            for (int j = 0; j + 1 < eccLen; ++j)
                remainder[static_cast<size_t>(j)] = remainder[static_cast<size_t>(j + 1)];
            remainder[static_cast<size_t>(eccLen - 1)] = 0;

            for (int j = 0; j < eccLen; ++j)
                remainder[static_cast<size_t>(j)] ^= gfMultiply(generator[static_cast<size_t>(j)], factor);
        }

        return remainder;
    }

    void appendBits(std::vector<uint8_t>& bits, uint32_t value, int bitCount)
    {
        for (int i = bitCount - 1; i >= 0; --i)
            bits.push_back(static_cast<uint8_t>((value >> i) & 1u));
    }

    uint32_t computeFormatBitsLevelM(int mask)
    {
        // Level M format indicator = 00
        const uint32_t data = static_cast<uint32_t>(mask & 0x07);
        uint32_t rem = data;
        for (int i = 0; i < 10; ++i)
            rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
        return ((data << 10) | rem) ^ 0x5412u;
    }

    uint32_t computeVersionBits(int version)
    {
        uint32_t rem = static_cast<uint32_t>(version);
        for (int i = 0; i < 12; ++i)
            rem = (rem << 1) ^ ((rem >> 11) * 0x1F25u);
        return (static_cast<uint32_t>(version) << 12) | rem;
    }

    bool maskCondition(int mask, int x, int y)
    {
        switch (mask)
        {
            case 0: return ((x + y) % 2) == 0;
            case 1: return (y % 2) == 0;
            case 2: return (x % 3) == 0;
            case 3: return ((x + y) % 3) == 0;
            case 4: return (((y / 2) + (x / 3)) % 2) == 0;
            case 5: return (((x * y) % 2) + ((x * y) % 3)) == 0;
            case 6: return ((((x * y) % 2) + ((x * y) % 3)) % 2) == 0;
            case 7: return ((((x + y) % 2) + ((x * y) % 3)) % 2) == 0;
            default: return false;
        }
    }

    int evaluatePenalty(const std::vector<uint8_t>& grid, int size)
    {
        int penalty = 0;
        auto at = [&](int x, int y) -> uint8_t { return grid[static_cast<size_t>(y * size + x)]; };

        // Rule 1: 5+ consecutive modules in row/col
        for (int y = 0; y < size; ++y)
        {
            uint8_t prev = at(0, y);
            int run = 1;
            for (int x = 1; x < size; ++x)
            {
                if (at(x, y) == prev)
                {
                    ++run;
                }
                else
                {
                    if (run >= 5)
                        penalty += 3 + (run - 5);
                    prev = at(x, y);
                    run = 1;
                }
            }
            if (run >= 5)
                penalty += 3 + (run - 5);
        }

        for (int x = 0; x < size; ++x)
        {
            uint8_t prev = at(x, 0);
            int run = 1;
            for (int y = 1; y < size; ++y)
            {
                if (at(x, y) == prev)
                {
                    ++run;
                }
                else
                {
                    if (run >= 5)
                        penalty += 3 + (run - 5);
                    prev = at(x, y);
                    run = 1;
                }
            }
            if (run >= 5)
                penalty += 3 + (run - 5);
        }

        // Rule 2: 2x2 blocks of same color
        for (int y = 0; y + 1 < size; ++y)
        {
            for (int x = 0; x + 1 < size; ++x)
            {
                auto c = at(x, y);
                if (c == at(x + 1, y) && c == at(x, y + 1) && c == at(x + 1, y + 1))
                    penalty += 3;
            }
        }

        // Rule 3: finder-like pattern 1011101 with 4 light modules on either side
        constexpr uint8_t p1[11] = { 1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0 };
        constexpr uint8_t p2[11] = { 0, 0, 0, 0, 1, 0, 1, 1, 1, 0, 1 };

        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x + 11 <= size; ++x)
            {
                bool m1 = true, m2 = true;
                for (int k = 0; k < 11; ++k)
                {
                    auto v = at(x + k, y);
                    if (v != p1[k]) m1 = false;
                    if (v != p2[k]) m2 = false;
                }
                if (m1 || m2)
                    penalty += 40;
            }
        }

        for (int x = 0; x < size; ++x)
        {
            for (int y = 0; y + 11 <= size; ++y)
            {
                bool m1 = true, m2 = true;
                for (int k = 0; k < 11; ++k)
                {
                    auto v = at(x, y + k);
                    if (v != p1[k]) m1 = false;
                    if (v != p2[k]) m2 = false;
                }
                if (m1 || m2)
                    penalty += 40;
            }
        }

        // Rule 4: dark ratio balance
        int darkCount = 0;
        for (auto v : grid)
            darkCount += v != 0 ? 1 : 0;

        const int total = size * size;
        const int percentDiff = std::abs(darkCount * 20 - total * 10);
        penalty += (percentDiff / total) * 10;

        return penalty;
    }
}

bool QrCodeGenerator::encodeText(const juce::String& textUtf8)
{
    moduleCount = 0;
    modules.clear();

    const auto* rawBytes = reinterpret_cast<const uint8_t*>(textUtf8.toRawUTF8());
    const int byteCount = static_cast<int>(std::strlen(reinterpret_cast<const char*>(rawBytes)));

    const VersionSpecM* chosenSpec = nullptr;
    for (const auto& spec : versionSpecsM)
    {
        const int countBits = spec.version <= 9 ? 8 : 16;
        const int neededBits = 4 + countBits + byteCount * 8;
        const int capacityBits = totalDataCodewordsFor(spec) * 8;
        if (neededBits <= capacityBits)
        {
            chosenSpec = &spec;
            break;
        }
    }

    if (chosenSpec == nullptr)
        return false;

    const auto& spec = *chosenSpec;
    const int totalDataCodewords = totalDataCodewordsFor(spec);
    const int capacityBits = totalDataCodewords * 8;

    // 1. Data bitstream (Byte mode: 0100)
    std::vector<uint8_t> bits;
    bits.reserve(static_cast<size_t>(capacityBits));
    appendBits(bits, 0x04u, 4);
    appendBits(bits, static_cast<uint32_t>(byteCount), spec.version <= 9 ? 8 : 16);
    for (int i = 0; i < byteCount; ++i)
        appendBits(bits, rawBytes[i], 8);

    // Terminator (up to 4 zeros)
    const int terminatorBits = juce::jmin(4, capacityBits - static_cast<int>(bits.size()));
    appendBits(bits, 0, terminatorBits);

    // Pad to byte boundary
    while ((bits.size() % 8) != 0)
        bits.push_back(0);

    std::vector<uint8_t> dataCodewords;
    dataCodewords.reserve(static_cast<size_t>(totalDataCodewords));
    for (size_t i = 0; i < bits.size(); i += 8)
    {
        uint8_t byte = 0;
        for (size_t b = 0; b < 8; ++b)
            byte = static_cast<uint8_t>((byte << 1) | bits[i + b]);
        dataCodewords.push_back(byte);
    }

    constexpr uint8_t padBytes[2] = { 0xECu, 0x11u };
    int padToggle = 0;
    while (static_cast<int>(dataCodewords.size()) < totalDataCodewords)
    {
        dataCodewords.push_back(padBytes[padToggle]);
        padToggle ^= 1;
    }

    // 2. Split into RS blocks and interleave data + ECC
    const auto rsGenerator = computeReedSolomonGenerator(spec.eccPerBlock);
    std::vector<std::vector<uint8_t>> dataBlocks;
    std::vector<std::vector<uint8_t>> eccBlocks;

    int offset = 0;
    auto pushBlocks = [&](int blockCount, int blockDataLen)
    {
        for (int b = 0; b < blockCount; ++b)
        {
            std::vector<uint8_t> block(dataCodewords.begin() + offset,
                                       dataCodewords.begin() + offset + blockDataLen);
            eccBlocks.push_back(computeReedSolomonRemainder(block.data(), blockDataLen, rsGenerator));
            dataBlocks.push_back(std::move(block));
            offset += blockDataLen;
        }
    };

    pushBlocks(spec.group1Blocks, spec.group1DataCodewords);
    pushBlocks(spec.group2Blocks, spec.group2DataCodewords);

    std::vector<uint8_t> finalCodewords;
    finalCodewords.reserve(static_cast<size_t>(spec.totalCodewords));

    const int maxDataBlockLen = juce::jmax(spec.group1DataCodewords, spec.group2DataCodewords);
    for (int i = 0; i < maxDataBlockLen; ++i)
        for (const auto& block : dataBlocks)
            if (i < static_cast<int>(block.size()))
                finalCodewords.push_back(block[static_cast<size_t>(i)]);

    for (int i = 0; i < spec.eccPerBlock; ++i)
        for (const auto& ecc : eccBlocks)
            finalCodewords.push_back(ecc[static_cast<size_t>(i)]);

    // 3. Build function patterns
    const int size = spec.version * 4 + 17;
    std::vector<uint8_t> baseGrid(static_cast<size_t>(size * size), 0);
    std::vector<uint8_t> isFunction(static_cast<size_t>(size * size), 0);

    auto setFunc = [&](int x, int y, bool dark)
    {
        if (x < 0 || y < 0 || x >= size || y >= size)
            return;
        baseGrid[static_cast<size_t>(y * size + x)] = dark ? 1u : 0u;
        isFunction[static_cast<size_t>(y * size + x)] = 1u;
    };

    auto drawFinder = [&](int cx, int cy)
    {
        for (int dy = -4; dy <= 4; ++dy)
        {
            for (int dx = -4; dx <= 4; ++dx)
            {
                const int dist = juce::jmax(std::abs(dx), std::abs(dy));
                const bool dark = (dist != 2 && dist != 4);
                setFunc(cx + dx, cy + dy, dark);
            }
        }
    };

    drawFinder(3, 3);
    drawFinder(size - 4, 3);
    drawFinder(3, size - 4);

    // Timing patterns
    for (int i = 0; i < size; ++i)
    {
        if (!isFunction[static_cast<size_t>(6 * size + i)])
            setFunc(i, 6, (i % 2) == 0);
        if (!isFunction[static_cast<size_t>(i * size + 6)])
            setFunc(6, i, (i % 2) == 0);
    }

    // Alignment patterns
    for (int iy = 0; iy < spec.alignmentCount; ++iy)
    {
        for (int ix = 0; ix < spec.alignmentCount; ++ix)
        {
            if ((ix == 0 && iy == 0)
                || (ix == spec.alignmentCount - 1 && iy == 0)
                || (ix == 0 && iy == spec.alignmentCount - 1))
                continue;

            const int cx = spec.alignmentCoords[ix];
            const int cy = spec.alignmentCoords[iy];
            for (int dy = -2; dy <= 2; ++dy)
            {
                for (int dx = -2; dx <= 2; ++dx)
                {
                    const int dist = juce::jmax(std::abs(dx), std::abs(dy));
                    setFunc(cx + dx, cy + dy, dist != 1);
                }
            }
        }
    }

    // Reserve format info & dark module
    for (int i = 0; i <= 8; ++i)
    {
        if (i != 6)
        {
            setFunc(8, i, false);
            setFunc(i, 8, false);
        }
    }
    for (int i = 0; i < 8; ++i)
        setFunc(size - 1 - i, 8, false);
    for (int i = 0; i < 7; ++i)
        setFunc(8, size - 1 - i, false);
    setFunc(8, size - 8, true);

    // Version info for V7+
    if (spec.version >= 7)
    {
        const uint32_t vBits = computeVersionBits(spec.version);
        for (int i = 0; i < 18; ++i)
        {
            const bool dark = ((vBits >> i) & 1u) != 0;
            const int a = size - 11 + (i % 3);
            const int b = i / 3;
            setFunc(a, b, dark);
            setFunc(b, a, dark);
        }
    }

    // 4. Place data bits in zigzag order
    int bitIndex = 0;
    const int totalDataBits = static_cast<int>(finalCodewords.size()) * 8;
    for (int right = size - 1; right >= 1; right -= 2)
    {
        if (right == 6)
            right = 5;

        const bool upward = (((right + 1) & 2) == 0);
        for (int step = 0; step < size; ++step)
        {
            const int y = upward ? (size - 1 - step) : step;
            for (int col = 0; col < 2; ++col)
            {
                const int x = right - col;
                if (isFunction[static_cast<size_t>(y * size + x)])
                    continue;

                bool dark = false;
                if (bitIndex < totalDataBits)
                {
                    const uint8_t cw = finalCodewords[static_cast<size_t>(bitIndex >> 3)];
                    dark = ((cw >> (7 - (bitIndex & 7))) & 1u) != 0;
                    ++bitIndex;
                }
                baseGrid[static_cast<size_t>(y * size + x)] = dark ? 1u : 0u;
            }
        }
    }

    // 5. Try all 8 masks and pick the lowest penalty score
    auto applyFormat = [&](std::vector<uint8_t>& grid, int mask)
    {
        const uint32_t fBits = computeFormatBitsLevelM(mask);
        auto setMod = [&](int x, int y, bool dark)
        {
            grid[static_cast<size_t>(y * size + x)] = dark ? 1u : 0u;
        };

        for (int i = 0; i <= 5; ++i)
            setMod(8, i, ((fBits >> i) & 1u) != 0);
        setMod(8, 7, ((fBits >> 6) & 1u) != 0);
        setMod(8, 8, ((fBits >> 7) & 1u) != 0);
        setMod(7, 8, ((fBits >> 8) & 1u) != 0);
        for (int i = 9; i < 15; ++i)
            setMod(14 - i, 8, ((fBits >> i) & 1u) != 0);

        for (int i = 0; i < 8; ++i)
            setMod(size - 1 - i, 8, ((fBits >> i) & 1u) != 0);
        for (int i = 8; i < 15; ++i)
            setMod(8, size - 15 + i, ((fBits >> i) & 1u) != 0);
        setMod(8, size - 8, true);
    };

    int bestPenalty = std::numeric_limits<int>::max();
    std::vector<uint8_t> bestGrid;

    for (int mask = 0; mask < 8; ++mask)
    {
        auto candidate = baseGrid;
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                if (!isFunction[static_cast<size_t>(y * size + x)] && maskCondition(mask, x, y))
                    candidate[static_cast<size_t>(y * size + x)] ^= 1u;
            }
        }
        applyFormat(candidate, mask);

        const int penalty = evaluatePenalty(candidate, size);
        if (penalty < bestPenalty)
        {
            bestPenalty = penalty;
            bestGrid = std::move(candidate);
        }
    }

    moduleCount = size;
    modules = std::move(bestGrid);
    return true;
}

bool QrCodeGenerator::getModule(int x, int y) const
{
    if (x < 0 || y < 0 || x >= moduleCount || y >= moduleCount)
        return false;

    return modules[static_cast<size_t>(y * moduleCount + x)] != 0;
}

void QrCodeGenerator::paint(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    if (!isValid() || bounds.isEmpty())
        return;

    constexpr int quietZone = 4;
    const int totalModules = moduleCount + quietZone * 2;
    const int side = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const int cellSize = juce::jmax(1, side / totalModules);
    const int drawSize = cellSize * totalModules;

    auto qrBounds = bounds.withSizeKeepingCentre(drawSize, drawSize);
    g.setColour(juce::Colours::white);
    g.fillRoundedRectangle(qrBounds.toFloat(), 6.0f);

    g.setColour(juce::Colours::black);
    const int originX = qrBounds.getX() + quietZone * cellSize;
    const int originY = qrBounds.getY() + quietZone * cellSize;

    for (int y = 0; y < moduleCount; ++y)
    {
        for (int x = 0; x < moduleCount; ++x)
        {
            if (getModule(x, y))
                g.fillRect(originX + x * cellSize, originY + y * cellSize, cellSize, cellSize);
        }
    }
}
