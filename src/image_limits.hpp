#pragma once
#include <cstddef>
#include <cstdint>

namespace iv {
// Animation can retain a canvas, a previous disposal buffer, the presented
// frame and a pending frame. Bound those separately from still-photo tiles.
inline constexpr int64_t maxAnimationPixels=12'000'000;
inline constexpr size_t maxAnimationBytes=96*1024*1024;
inline constexpr int64_t maxStillPixels=64'000'000;
inline constexpr int64_t maxJpegPixels=200'000'000;
inline constexpr size_t maxEncodedBytes=128*1024*1024;
} // namespace iv
