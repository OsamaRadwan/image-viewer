#include "image_limits.hpp"
#include "containers.hpp"
#include <array>
#include <cstring>
#include <limits>
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include <miniz.h>

namespace iv {
namespace {
void verify(bool valid) { if (!valid) throw Error::damaged; }
void limit(bool valid) { if (!valid) throw Error::tooLarge; }
uint32_t be(Bytes b) {
    verify(b.size()>=4);
    return (uint32_t(b[0])<<24)|(b[1]<<16)|(b[2]<<8)|b[3];
}
uint16_t le16(Bytes b) {
    verify(b.size()>=2);
    return b[0]|(b[1]<<8);
}
uint32_t le(Bytes b) {
    verify(b.size()>=4);
    return le16(b)|(uint32_t(le16(b.subspan(2)))<<16);
}
void setLe(uint8_t* p,uint32_t value) {
    for (int i=0;i<4;++i) p[i]=uint8_t(value>>(8*i));
}
bool tag(Bytes b,const char* id) {
    return b.size()>=4 && !std::memcmp(b.data(),id,4);
}
constexpr auto crcTable=[] {
    std::array<uint32_t,256> table{};
    for (uint32_t i=0;i<256;i++) {
        uint32_t v=i;
        for (int j=0;j<8;j++) v=(v&1) ? (v>>1)^0xedb88320u : v>>1;
        table[i]=v;
    }
    return table;
}();
uint32_t crc(Bytes b) {
    uint32_t c=~0u;
    for (auto byte:b) c=(c>>8)^crcTable[(c^byte)&255];
    return ~c;
}
void push32(Data& out,uint32_t v) {
    for (int i=24;i>=0;i-=8) out.push_back(uint8_t(v>>i));
}
void chunk(Data& out,const char* name,Bytes part) {
    push32(out,uint32_t(part.size()));
    size_t start=out.size();
    out.insert(out.end(),name,name+4);
    out.insert(out.end(),part.begin(),part.end());
    push32(out,crc(Bytes(out).subspan(start)));
}
} // namespace

bool Container::parsePng(Bytes b) {
    // Stop at IDAT on ordinary PNGs. Only animated files enter the frame parser.
    if (b.size()<33 || be(b.subspan(8))!=13 || !tag(b.subspan(12),"IHDR")) return false;
    bool animated=false;
    for (size_t pos=33;pos+12<=b.size();) {
        if (tag(b.subspan(pos+4),"IDAT")) return false;
        if (tag(b.subspan(pos+4),"acTL")) { animated=true; break; }
        pos+=12+size_t(be(b.subspan(pos)));
    }
    if (!animated) return false;
    limit(b.size()<=maxAnimationBytes);
    verify(crc(b.subspan(12,17))==be(b.subspan(29)));
    width=int(be(b.subspan(16))); height=int(be(b.subspan(20)));
    verify(width>0 && height>0);
    limit(width<=100000 && height<=100000 && int64_t(width)*height<=maxAnimationPixels);
    shared.push_back(b.subspan(24,5)); // original depth, color type and interlace
    uint32_t count=0, number=0;
    bool seenData=false, firstIsDefault=false, finished=false;
    size_t chunks=0;
    for (size_t pos=33;pos+12<=b.size();) {
        limit(++chunks<=500000);
        size_t length=be(b.subspan(pos));
        verify(length<=b.size()-pos-12);
        Bytes type=b.subspan(pos+4,4), part=b.subspan(pos+8,length);
        verify(crc(b.subspan(pos+4,length+4))==be(b.subspan(pos+8+length)));
        if (tag(type,"acTL")) {
            verify(!count && !seenData && length==8);
            count=be(part);
            verify(count!=0);
            limit(count<=100000);
            plays=be(part.subspan(4));
        } else if (tag(type,"fcTL")) {
            verify(length==26 && count && frames.size()<count && be(part)==number++);
            verify(frames.empty() || !frames.back().pieces.empty());
            FramePart f;
            int w=int(be(part.subspan(4))),h=int(be(part.subspan(8)));
            int x=int(be(part.subspan(12))),y=int(be(part.subspan(16)));
            verify(w>0 && h>0 && x>=0 && y>=0 && x<=width-w && y<=height-h);
            if (!seenData) {
                verify(frames.empty() && w==width && h==height);
                firstIsDefault=true;
            }
            f.rect={x,y,w,h};
            int n=part[20]*256+part[21],d=part[22]*256+part[23];
            if (!d) d=100;
            f.delay=std::max(1,(n*1000+d/2)/d);
            verify(part[24]<=2 && part[25]<=1);
            f.disposal=part[24];
            f.over=part[25]==1;
            frames.push_back(std::move(f));
        } else if (tag(type,"IDAT")) {
            seenData=true;
            // Some files have a separate fallback still before the first fcTL.
            if (firstIsDefault) {
                verify(frames.size()==1);
                frames.front().pieces.push_back(part);
            } else verify(frames.empty());
        } else if (tag(type,"fdAT")) {
            verify(length>=4 && seenData && !frames.empty() && be(part)==number++);
            verify(!firstIsDefault || frames.size()>1);
            frames.back().pieces.push_back(part.subspan(4));
        } else if (tag(type,"IEND")) {
            verify(!length);
            finished=true; break;
        } else if (!seenData && (tag(type,"PLTE") || tag(type,"tRNS") ||
                   tag(type,"iCCP") || tag(type,"sRGB") || tag(type,"gAMA") || tag(type,"cHRM"))) {
            shared.push_back(b.subspan(pos,length+12));
        } else verify((type[0]&32)!=0);
        pos+=length+12;
    }
    verify(finished && seenData && count && frames.size()==count && !frames.back().pieces.empty());
    return true;
}

Data Container::makePng(size_t index) const {
    const auto& f=frames.at(index);
    Data out{137,80,78,71,13,10,26,10}, header;
    push32(header,f.rect.w); push32(header,f.rect.h);
    header.insert(header.end(),shared[0].begin(),shared[0].end());
    chunk(out,"IHDR",header);
    for (size_t i=1;i<shared.size();++i) out.insert(out.end(),shared[i].begin(),shared[i].end());
    for (auto data:f.pieces) chunk(out,"IDAT",data);
    chunk(out,"IEND",{});
    return out;
}

// Windows cursors use the same payload as icons, but the directory fields
// in front of each image describe a hot spot instead of a bit depth.
Data largestIcon(Bytes b) {
    verify(b.size()>=6 && !le16(b) && (le16(b.subspan(2))==1 || le16(b.subspan(2))==2));
    size_t count=le16(b.subspan(4));
    verify(count && 6+16*count<=b.size());
    bool cursor=b[2]==2;
    Bytes chosen,dir;
    int best=0;
    for (size_t n=0;n<count;++n) {
        Bytes entry=b.subspan(6+16*n,16);
        size_t size=le(entry.subspan(8)),offset=le(entry.subspan(12));
        if (offset<6+count*16 || offset+size>b.size() || size<12) continue;
        int score=(entry[0]?entry[0]:256)*(entry[1]?entry[1]:256)*256+
                  (cursor?0:std::min(64,int(le16(entry.subspan(6)))));
        if (score>best) { chosen=b.subspan(offset,size); dir=entry; best=score; }
    }
    verify(!chosen.empty());
    // Embedded PNG entries are complete images. Some valid icons contain an
    // RGB PNG rather than the 32-bit DIB expected by the Windows ICO reader.
    if (tag(chosen,"\x89PNG")) return {chosen.begin(),chosen.end()};
    Data out{0,0,1,0,1,0};
    out.insert(out.end(),dir.begin(),dir.end());
    if (cursor) {
        out[10]=1; out[11]=0;
        out[12]=chosen.size()>=16?chosen[14]:0;
        out[13]=0;
    }
    setLe(out.data()+18,22);
    out.insert(out.end(),chosen.begin(),chosen.end());
    return out;
}

Data macIcon(Bytes b) {
    verify(b.size()>=8 && tag(b,"icns") && be(b.subspan(4))==b.size());
    Bytes best;
    uint32_t edge=0;
    for (size_t k=8;k+8<=b.size();) {
        size_t n=be(b.subspan(k+4));
        verify(n>=8 && k+n<=b.size());
        auto item=b.subspan(k+8,n-8);
        if (item.size()>=24 && tag(item,"\x89PNG") && be(item.subspan(16))>edge) {
            best=item; edge=be(item.subspan(16));
        }
        k+=n;
    }
    if (best.empty()) throw Error::unsupported;
    return {best.begin(),best.end()};
}

Data wrapDib(Bytes b) {
    size_t hdr=le(b);
    verify((hdr==12 || hdr==40 || hdr==52 || hdr==56 || hdr==108 || hdr==124) && b.size()>=hdr);
    unsigned bits=le16(b.subspan(hdr==12?10:14));
    size_t colors=hdr==12?0:le(b.subspan(32));
    if (!colors && bits<=8) colors=1u<<bits;
    size_t offset=hdr+colors*(hdr==12?3:4);
    if (hdr==40) {
        unsigned compression=le(b.subspan(16));
        if (compression==3 || compression==6) offset+=compression==3?12:16;
    }
    verify(offset<b.size());
    Data out(14);
    out[0]='B'; out[1]='M';
    setLe(out.data()+2,uint32_t(b.size()+14));
    setLe(out.data()+10,uint32_t(offset+14));
    out.insert(out.end(),b.begin(),b.end());
    return out;
}

namespace {
// Advance over complete marker segments before reading entropy data. A
// thumbnail nested in Exif is not a frame, and FF 00 is a literal FF.
size_t jpegSize(Bytes b) {
    if (b.size()<4 || b[0]!=255 || b[1]!=0xd8) return 0;
    bool scan=false;
    for (size_t i=2;i<b.size();) {
        if (b[i]!=255) {
            if (!scan) return 0;
            ++i;
            continue;
        }
        while (i<b.size() && b[i]==255) ++i;
        if (i==b.size()) return 0;
        unsigned marker=b[i++];
        if (marker==0xd9) return scan?i:0;
        if (marker==0xd8) return 0;
        if (!marker || marker==1 || (marker>=0xd0 && marker<=0xd7)) continue;
        if (i+2>b.size()) return 0;
        size_t length=(b[i]<<8)|b[i+1];
        if (length<2 || length>b.size()-i) return 0;
        if (marker==0xda) scan=true;
        i+=length;
    }
    return 0;
}
} // namespace

Data embeddedJpeg(Bytes input) {
    Bytes best;
    unsigned attempts=0;
    for (size_t pos=0;pos+3<input.size() && attempts<128;++pos) {
        if (input[pos]!=255 || input[pos+1]!=0xd8 || input[pos+2]!=255) continue;
        ++attempts;
        auto len=jpegSize(input.subspan(pos));
        if (len>best.size()) best=input.subspan(pos,len);
        if (len) pos+=len-1;
    }
    if (best.empty()) throw Error::unsupported;
    return {best.begin(),best.end()};
}

void Container::parseMjpeg(Bytes input) {
    limit(input.size()<=maxAnimationBytes);
    jpeg=true;
    while (!input.empty()) {
        size_t length=jpegSize(input);
        verify(length);
        limit(frames.size()<100000);
        frames.push_back({});
        frames.back().pieces.push_back(input.first(length));
        input=input.subspan(length);
        while (!input.empty() && (input[0]==0 || input[0]=='\r' || input[0]=='\n'))
            input=input.subspan(1);
    }
    verify(!frames.empty());
}

Data mergedPng(Bytes input) {
    // Only read the standard, flattened PNG. No member is extracted to disk.
    mz_zip_archive archive{};
    verify(mz_zip_reader_init_mem(&archive,input.data(),input.size(),MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY));
    struct Close { mz_zip_archive* zip; ~Close() { mz_zip_reader_end(zip); } } close{&archive};
    int i=mz_zip_reader_locate_file(&archive,"mergedimage.png",nullptr,MZ_ZIP_FLAG_CASE_SENSITIVE);
    if (i<0) throw Error::unsupported;
    mz_zip_archive_file_stat stat{};
    verify(mz_zip_reader_file_stat(&archive,i,&stat) && !stat.m_is_encrypted && stat.m_uncomp_size>=33);
    limit(stat.m_uncomp_size<=maxEncodedBytes);
    Data out(size_t(stat.m_uncomp_size));
    verify(mz_zip_reader_extract_to_mem(&archive,i,out.data(),out.size(),0) && tag(out,"\x89PNG"));
    return out;
}

void Container::parseAni(Bytes b) {
    limit(b.size()<=maxAnimationBytes);
    verify(b.size()>=12 && tag(b,"RIFF") && tag(b.subspan(8),"ACON"));
    size_t end=8+size_t(le(b.subspan(4)));
    verify(end>=12 && end<=b.size());
    Bytes header,order,rate;
    auto parts=[&](Bytes data,bool list) {
        for (size_t j=0;j+8<=data.size();) {
            size_t len=le(data.subspan(j+4));
            verify(len<=data.size()-j-8);
            Bytes id=data.subspan(j,4),payload=data.subspan(j+8,len);
            if (!list && tag(id,"anih")) header=payload;
            if (!list && tag(id,"seq ")) order=payload;
            if (!list && tag(id,"rate")) rate=payload;
            if (list && tag(id,"icon")) {
                limit(frames.size()<100000);
                frames.push_back({});
                frames.back().pieces.push_back(payload);
            }
            j+=8+len+(len&1);
        }
    };
    parts(b.subspan(12,end-12),false);
    for (size_t k=12;k+8<=end;) {
        size_t n=le(b.subspan(k+4));
        verify(n<=end-k-8);
        if (tag(b.subspan(k),"LIST") && n>=4 && tag(b.subspan(k+8),"fram"))
            parts(b.subspan(k+12,n-4),true);
        k+=8+n+(n&1);
    }
    verify(header.size()>=36 && le(header)>=36 && !frames.empty() && le(header.subspan(4))==frames.size());
    if (!(le(header.subspan(32))&1)) throw Error::unsupported;
    size_t steps=le(header.subspan(8));
    if (!steps) steps=frames.size();
    limit(steps<=100000);
    verify((order.empty() || order.size()>=steps*4) && (rate.empty() || rate.size()>=steps*4));
    for (size_t i=0;i<steps;i++) {
        unsigned index=order.empty()?unsigned(i%frames.size()):le(order.subspan(i*4));
        verify(index<frames.size());
        uint64_t ticks=rate.empty()?le(header.subspan(28)):le(rate.subspan(i*4));
        sequence.push_back(index);
        rates.push_back(int(std::clamp<uint64_t>((ticks*1000+30)/60,1,INT32_MAX)));
    }
}
} // namespace iv
