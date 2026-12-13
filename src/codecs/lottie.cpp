#include "reader.hpp"
#include <miniz.h>
#include <thorvg.h>
#include <rapidjson/document.h>
#include <string>

namespace iv::codec {
namespace {
using rapidjson::Document;
using rapidjson::Value;
constexpr size_t maxDocument=16*1024*1024;

void parse(Document& json,Input bytes) {
    check(bytes.size()<=maxDocument,Status::tooLarge);
    check(!bytes.empty() && !std::memchr(bytes.data(),0,bytes.size()));
    json.Parse<rapidjson::kParseIterativeFlag|rapidjson::kParseValidateEncodingFlag>(
        reinterpret_cast<const char*>(bytes.data()),bytes.size());
    check(!json.HasParseError() && json.IsObject());
}
const Value& field(const Value& object,const char* name) {
    check(object.IsObject() && object.HasMember(name));
    return object[name];
}
double number(const Value& object,const char* name) {
    auto& value=field(object,name);
    check(value.IsNumber() && std::isfinite(value.GetDouble()));
    return value.GetDouble();
}
void inspect(const Value& value,unsigned depth,unsigned& count) {
    check(depth<80 && ++count<=500000,Status::tooLarge);
    if (value.IsNumber()) check(std::abs(value.GetDouble())<1e9,Status::tooLarge);
    if (value.IsArray()) {
        for (const auto& item:value.GetArray()) inspect(item,depth+1,count);
    } else if (value.IsObject()) {
        for (auto it=value.MemberBegin();it!=value.MemberEnd();++it) inspect(it->value,depth+1,count);
    }
}
std::vector<uint8_t> contents(mz_zip_archive& archive,const std::string& name) {
    int index=mz_zip_reader_locate_file(&archive,name.c_str(),nullptr,MZ_ZIP_FLAG_CASE_SENSITIVE);
    check(index>=0);
    mz_zip_archive_file_stat info{};
    check(mz_zip_reader_file_stat(&archive,index,&info) && !info.m_is_encrypted);
    check(info.m_uncomp_size && info.m_uncomp_size<=maxDocument,Status::tooLarge);
    std::vector<uint8_t> bytes(size_t(info.m_uncomp_size));
    check(mz_zip_reader_extract_to_mem(&archive,index,bytes.data(),bytes.size(),0));
    return bytes;
}
std::vector<uint8_t> dotLottie(Input bytes) {
    mz_zip_archive archive{};
    check(mz_zip_reader_init_mem(&archive,bytes.data(),bytes.size(),MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY));
    struct Close { mz_zip_archive* zip; ~Close() { mz_zip_reader_end(zip); } } close{&archive};
    Document manifest;
    parse(manifest,contents(archive,"manifest.json"));
    const auto& list=field(manifest,"animations");
    check(list.IsArray() && !list.Empty());
    const auto* id=&field(list[0],"id");
    if (manifest.HasMember("initial") && manifest["initial"].IsObject() && manifest["initial"].HasMember("animation"))
        id=&manifest["initial"]["animation"];
    check(id->IsString() && id->GetStringLength()>0 && id->GetStringLength()<=255);
    std::string key(id->GetString(),id->GetStringLength());
    check(key.find_first_of("/\\") == key.npos && key.find('\0')==key.npos);
    auto path="a/"+key+".json";
    if (mz_zip_reader_locate_file(&archive,path.c_str(),nullptr,MZ_ZIP_FLAG_CASE_SENSITIVE)<0)
        path="animations/"+key+".json";
    return contents(archive,path);
}

class VectorAnimation final : public Reader {
    std::unique_ptr<tvg::Animation> animation;
    std::unique_ptr<tvg::SwCanvas> canvas;
    unsigned current{},count{};
    double frameTime{};
    static void success(tvg::Result result) { check(result==tvg::Result::Success); }
    void draw() {
        success(canvas->draw(true));
        success(canvas->sync());
        // Round absolute timestamps so a 60 Hz sticker alternates 16 and 17 ms.
        if (count>1)
            frame.delay=std::max(1,int(std::round((current+1)*frameTime)-std::round(current*frameTime)));
    }
public:
    void init(Input bytes) {
        Document json;
        parse(json,bytes);
        unsigned nodes=0;
        inspect(json,0,nodes);
        auto w=number(json,"w"),h=number(json,"h"),rate=number(json,"fr");
        auto n=number(json,"op")-number(json,"ip");
        check(w>=1 && h>=1 && w<=100000 && h<=100000 && std::floor(w)==w && std::floor(h)==h);
        check(rate>=0.01 && rate<=240 && n>=1 && n<=100000);
        const auto& layers=field(json,"layers");
        check(layers.IsArray() && !layers.Empty() && layers.Size()<=4096);
        // This build has no file loader, expression interpreter or raster
        // asset reader. Reject dependencies that would silently go missing.
        if (json.HasMember("assets")) {
            auto& assets=json["assets"];
            check(assets.IsArray());
            for (auto& asset:assets.GetArray())
                check(asset.IsObject() && !asset.HasMember("p"),Status::unsupported);
        }
        allocate(int(w),int(h),true);
        frame.premultiplied=true;
        static const auto result=tvg::Initializer::init(0);
        success(result);
        animation.reset(tvg::Animation::gen());
        canvas.reset(tvg::SwCanvas::gen());
        check(animation && canvas,Status::tooLarge);
        auto* picture=animation->picture();
        check(picture!=nullptr);
        success(picture->load(reinterpret_cast<const char*>(bytes.data()),uint32_t(bytes.size()),"lot",nullptr,true));
        auto frames=animation->totalFrame();
        check(frames>0 && frames<=100000 && std::abs(n-frames)<1.01);
        count=unsigned(std::ceil(frames));
        frameTime=1000.0/rate;
        success(canvas->target(reinterpret_cast<uint32_t*>(pixels.data()),frame.width,frame.width,frame.height,
                               tvg::ColorSpace::ABGR8888));
        success(canvas->add(picture));
        draw();
    }
    void next() override {
        current=(current+1)%count;
        success(animation->frame(float(current)));
        success(canvas->update());
        draw();
    }
};
} // namespace
Handle lottie(Input input) {
    check(input.size()>=2 && input.size()<=maxDocument);
    std::vector<uint8_t> extracted;
    if (input[0]=='P' && input[1]=='K') extracted=dotLottie(input);
    if (input[0]==31 && input[1]==139) extracted=inflateGzip(input);
    auto result=std::make_unique<VectorAnimation>();
    result->init(extracted.empty()?input:Input(extracted));
    return result;
}
} // namespace iv::codec
