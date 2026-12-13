#pragma once

#include "view.hpp"
#include <memory>
#include <string>

namespace iv {

enum class Error { none, damaged, missing, codec, tooLarge, unsupported, changed };
struct FileIdentity {
    uint64_t bytes{}, modified{}, fileId{};
    uint32_t volume{};
    bool identified{};
    bool operator==(const FileIdentity&) const = default;
};
struct Image : FileIdentity {
    int width{}, height{}, orientation{1};
    std::wstring format;
    Pixels pixels;
    Rect region{};
    Error error{};
    int duration{};  // milliseconds, zero for a still
    bool last{};      // last frame of the final play
};

struct Request {
    std::wstring path;
    int width{}, height{}; // size of physical viewport
    int turns{};
    Rect crop{};           // if nonempty, load original pixels in this region
    bool jpegOnly{};       // speculative neighbor loads must never start an animation
};

bool supported(const std::wstring& name);
bool localPath(const std::wstring& path);
std::wstring filename(const std::wstring& path);
std::wstring folder(const std::wstring& path);
std::wstring formatFor(const std::wstring& path);

// Keep a Decoder on the worker that initialized COM. Only animations retain
// encoded bytes or a codec between requests. File handles never escape open().
class Decoder {
public:
    Decoder();
    ~Decoder();
    Image open(const Request& request);
    Image next();
    void clear();
private:
    struct Impl;
    std::unique_ptr<Impl> p;
};
} // namespace iv
