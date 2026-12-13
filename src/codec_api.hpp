#pragma once
#include <cstddef>
#include <cstdint>

// This is the only boundary between the viewer and the optional native codec
// module. The viewer owns the compressed memory. The module owns its decoder,
// straight RGBA buffer and profile until the next call or close.
namespace iv::codec {
enum class Status { ok, invalid, tooLarge, unsupported, unavailable };
struct Frame {
    uint8_t* rgba{};
    const uint8_t* profile{};
    size_t profileSize{};
    int width{},height{},orientation{1};
    int delay{};
    bool last{},premultiplied{};
};
struct Api {
    uint32_t version;
    Status (*open)(const wchar_t*,const uint8_t*,size_t,void**,Frame*) noexcept;
    Status (*next)(void*,Frame*) noexcept;
    void (*close)(void*) noexcept;
};
inline constexpr uint32_t version=1;
using Entry=const Api* (*)() noexcept;
} // namespace iv
