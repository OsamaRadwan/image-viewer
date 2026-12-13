#pragma once
#include "decode.hpp"
#include <span>

namespace iv {
using Bytes = std::span<const uint8_t>;
using Data = std::vector<uint8_t>;

// These ranges refer to the worker's immutable encoded file. Do not keep a
// decoded copy of each frame, even for a long animation.
struct FramePart {
    Rect rect{};
    int delay{};
    int disposal{};  // 0 keep, 1 clear, 2 previous
    bool over{};
    std::vector<Bytes> pieces;
};
struct Container {
    std::vector<FramePart> frames;
    std::vector<Bytes> shared;
    std::vector<unsigned> sequence;
    std::vector<int> rates;
    int width{}, height{};
    uint32_t plays{};
    bool jpeg{};
    bool parsePng(Bytes input);
    void parseAni(Bytes input);
    void parseMjpeg(Bytes input);
    Data makePng(size_t frame) const;
};

Data largestIcon(Bytes input);
Data macIcon(Bytes input);
Data wrapDib(Bytes input);
Data embeddedJpeg(Bytes input);
Data mergedPng(Bytes input);
} // namespace iv
