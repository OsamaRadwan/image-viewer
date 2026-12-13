#include "view.hpp"
#include <cstring>

namespace iv {
using std::clamp;
using std::max;
using std::min;
using std::lround;

Orientation Orientation::fromExif(int code) {
    if (code < 1 || code > 8) return {};
    return {code >= 5, code == 2 || code == 3 || code == 6 || code == 7,
            code == 3 || code == 4 || code == 7 || code == 8};
}

void Orientation::rotate() {
    *this = {!swap, !reverseY, reverseX};
}

void View::reset(int w, int h, int exif) {
    rawW = w; rawH = h;
    orientation = Orientation::fromExif(exif);
    fit();
}

void View::viewport(int w, int h) {
    int dx = (w-width)/2, dy = (h-height)/2;
    width = max(1,w); height = max(1,h);
    if (fitted) fit();
    else pan(dx,dy);
}

void View::layout() {
    drawW = max(1,int(lround(imageW()*scale)));
    drawH = max(1,int(lround(imageH()*scale)));
}

void View::fit() {
    fitted = true;
    if (!rawW || !rawH) { scale=1; left=top=drawW=drawH=0; return; }
    scale = min({1.0, double(max(1,width))/imageW(), double(max(1,height))/imageH()});
    layout();
    pan(0,0);
}

void View::zoom(double target, int x, int y) {
    if (!rawW || !rawH) return;
    double u = clamp(double(x-left)/drawW,0.0,1.0);
    double v = clamp(double(y-top)/drawH,0.0,1.0);
    scale = clamp(target, min({0.01, double(width)/imageW(), double(height)/imageH()}), 32.0);
    fitted = false;
    layout();
    left = x - int(lround(u*drawW));
    top = y - int(lround(v*drawH));
    pan(0,0);
}

void View::pan(int dx, int dy) {
    left = drawW <= width ? (width-drawW)/2 : clamp(left+dx,width-drawW,0);
    top = drawH <= height ? (height-drawH)/2 : clamp(top+dy,height-drawH,0);
}

void View::rotate() {
    orientation.rotate();
    fit();
}

Rect View::visible(int extra) const {
    if (!rawW || !rawH) return {};
    auto range = [extra](int origin, int length, int client, int raw, bool reverse) {
        int a = max(0,int(std::floor(-double(origin)*raw/length))-extra);
        int b = min(raw,int(std::ceil(double(client-origin)*raw/length))+extra);
        return std::pair{reverse ? raw-b : a, b-a};
    };
    auto x = range(left,drawW,width,imageW(),orientation.reverseX);
    auto y = range(top,drawH,height,imageH(),orientation.reverseY);
    if (orientation.swap) std::swap(x,y);
    return {x.first,y.first,x.second,y.second};
}

Rect View::detailRegion() const {
    // Full 12 MP stills are cheap to keep during inspection. For a large
    // photo request only visible pixels plus a margin for subsequent drags.
    if (int64_t(rawW)*rawH <= 12500000) return {0,0,rawW,rawH};
    Rect r = visible(384);
    if (int64_t(r.w)*r.h > 12500000) r = visible(1);
    r.w += r.x & 1; r.h += r.y & 1;
    r.x &= ~1; r.y &= ~1; // WebP crops on even coordinates.
    return r;
}

namespace {
struct Sample { int a, b; unsigned fraction; };

std::vector<Sample> axis(int first, int count, int extent, int raw, bool flip,
                         int origin, int length, int pixels, int stride, bool sharp) {
    std::vector<Sample> table(count);
    const double step = double(raw)*pixels/(double(extent)*length);
    for (int i=0; i<count; ++i) {
        double d = (flip ? extent-first-i-0.5 : first+i+0.5)*step
                   - double(origin)*pixels/length - 0.5;
        d = clamp(d,0.0,double(pixels-1));
        if (sharp) d = std::round(d);
        int a = int(d);
        table[i] = {a*stride, min(a+1,pixels-1)*stride, unsigned((d-a)*256+0.5)};
    }
    return table;
}

inline uint32_t blend(uint32_t a, uint32_t b, uint32_t t) {
    constexpr uint32_t mask = 0x00ff00ff;
    uint32_t rb = (((a&mask)*(256-t) + (b&mask)*t + 0x00800080) >> 8) & mask;
    uint32_t ag = ((((a>>8)&mask)*(256-t) + ((b>>8)&mask)*t + 0x00800080)) & (mask<<8);
    return rb | ag;
}
}

void View::render(Pixels& out, const Pixels& source, Rect crop,
                  uint32_t bg, uint32_t check, int tile, bool opaque, bool preview) const {
    if (source.data.empty() || !drawW || !drawH) return;
    int w = min(width,drawW), h = min(height,drawH);
    out.resize(w,h);
    bool swap = orientation.swap;
    // Direct row copies cover the common cases of a fitted JPEG and a
    // native-pixel crop. Opaque pixels need no alpha or checkerboard pass.
    if (opaque && !swap && !orientation.reverseX && !orientation.reverseY &&
        ((source.w==drawW && source.h==drawH && crop.w==rawW && crop.h==rawH) ||
         (drawW==rawW && drawH==rawH && crop.w==source.w && crop.h==source.h))) {
        int x=max(0,-left)-crop.x, y=max(0,-top)-crop.y;
        if (x>=0 && y>=0 && x+w<=source.w && y+h<=source.h) {
            for (int j=0;j<h;++j)
                std::memcpy(out.data.data()+j*w,source.data.data()+(y+j)*source.w+x,size_t(w)*4);
            return;
        }
    }
    bool sharp = preview || (scale >= 2 && crop.w == source.w && crop.h == source.h);
    auto xs = axis(max(0,-left),w,drawW,imageW(),orientation.reverseX,
                   swap?crop.y:crop.x,swap?crop.h:crop.w,swap?source.h:source.w,
                   swap?source.w:1,sharp);
    auto ys = axis(max(0,-top),h,drawH,imageH(),orientation.reverseY,
                   swap?crop.x:crop.y,swap?crop.w:crop.h,swap?source.w:source.h,
                   swap?1:source.w,sharp);
    auto dst = out.data.data();
    auto src = source.data.data();
    if (opaque && sharp) {
        for (int y=0; y<h; ++y) {
            const auto row = src+ys[y].a;
            for (int x=0; x<w; ++x) *dst++ = row[xs[x].a];
        }
        return;
    }
    for (int y=0; y<h; ++y) {
        auto v = ys[y];
        const uint32_t *a = src+v.a, *b = src+v.b;
        int row = (y-min(0,top))/tile;
        for (int x=0; x<w; ++x) {
            auto u = xs[x];
            uint32_t color = a[u.a];
            if (u.fraction) color = blend(color,a[u.b],u.fraction);
            if (v.fraction) color = blend(color,blend(b[u.a],b[u.b],u.fraction),v.fraction);
            if (color < 0xff000000u) {
                auto under = ((row+(x-min(0,left))/tile)&1) ? bg : check;
                uint32_t alpha = 255-(color>>24);
                color += blend(0,under,alpha+(alpha>>7)) & 0xffffff;
            }
            *dst++ = color;
        }
    }
}
} // namespace iv
