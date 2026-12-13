// Creates the JPEG XR sample with Windows' encoder. Used only by -Test.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
using Microsoft::WRL::ComPtr;

void check(HRESULT hr) { if (FAILED(hr)) throw hr; }
void generate() {
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                           IID_PPV_ARGS(factory.GetAddressOf())));
    ComPtr<IWICStream> stream;
    check(factory->CreateStream(&stream));
    check(stream->InitializeFromFilename(L".build\\fixtures\\formats\\sample.jxr",GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;
    check(factory->CreateEncoder(GUID_ContainerFormatWmp,nullptr,&encoder));
    check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    check(encoder->CreateNewFrame(&frame,&options));
    check(frame->Initialize(options.Get()));
    check(frame->SetSize(96,64));
    WICPixelFormatGUID format=GUID_WICPixelFormat24bppBGR;
    check(frame->SetPixelFormat(&format));
    if (format!=GUID_WICPixelFormat24bppBGR) throw HRESULT(E_FAIL);
    std::array<BYTE,96*64*3> rgb{};
    for (int y=0;y<64;++y) for (int x=0;x<96;++x) {
        auto* p=rgb.data()+(96*y+x)*3;
        p[0]=y>=32?255:0;
        p[1]=x>=48?255:0;
        p[2]=(x>=48)==(y>=32)?255:0;
    }
    check(frame->WritePixels(64,96*3,UINT(rgb.size()),rgb.data()));
    check(frame->Commit());
    check(encoder->Commit());
}
int main() {
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if (FAILED(hr)) return 1;
    try {
        generate();
        for (auto path:{L".build\\fixtures\\formats\\sample.hdp",L".build\\fixtures\\formats\\sample.wdp"})
            if (!CopyFileW(L".build\\fixtures\\formats\\sample.jxr",path,FALSE)) throw HRESULT(E_FAIL);
    } catch (HRESULT code) {
        std::printf("Could not encode the JPEG XR fixture (%08lx)\n",static_cast<unsigned long>(code));
        CoUninitialize(); return 1;
    }
    CoUninitialize();
    return 0;
}
