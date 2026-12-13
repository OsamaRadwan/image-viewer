#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace iv {

struct Rect {
    int x{}, y{}, w{}, h{};
    bool contains(Rect r) const {
        return x <= r.x && y <= r.y && x+w >= r.x+r.w && y+h >= r.y+r.h;
    }
    bool operator==(const Rect&) const = default;
};

struct Pixels {
    int w{}, h{};
    std::vector<uint32_t> data; // top-down premultiplied BGRA
    void resize(int width, int height) {
        w = width; h = height;
        data.resize(size_t(w)*h);
    }
};

struct Orientation {
    bool swap{}, reverseX{}, reverseY{};
    static Orientation fromExif(int code);
    void rotate();
};

// The viewport is expressed in physical pixels. A raw source rectangle always
// refers to unrotated file pixels, including after a temporary view rotation.
class View {
public:
    int rawW{}, rawH{}, width{}, height{};
    Orientation orientation{};
    bool fitted{true};
    double scale{1.0};
    int left{}, top{}, drawW{}, drawH{};

    int imageW() const { return orientation.swap ? rawH : rawW; }
    int imageH() const { return orientation.swap ? rawW : rawH; }
    bool movable() const { return drawW > width || drawH > height; }
    void reset(int w, int h, int exif);
    void viewport(int w, int h);
    void fit();
    void zoom(double target, int x, int y);
    void pan(int dx, int dy);
    void rotate();
    Rect visible(int extra = 0) const;
    Rect detailRegion() const;
    void render(Pixels& out, const Pixels& source, Rect crop, uint32_t bg,
                uint32_t check, int tile, bool opaque=false, bool preview=false) const;
private:
    void layout();
};

} // namespace iv
