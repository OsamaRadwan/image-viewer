#pragma once

#include <string_view>

namespace iv {
struct FileType {
    std::wstring_view name;
    std::wstring_view extensions;
    std::wstring_view group;
};

// Keep the chooser, directory scanner, installer and tests on one list.
// Only register a file type after adding a real decoding fixture for it.
inline constexpr FileType fileTypes[] = {
    {L"JPEG", L"jpg jpeg jpe jfif jif jfi", L"Photos"},
    {L"PNG", L"png apng", L"Photos"},
    {L"WebP", L"webp", L"Photos"},
    {L"GIF", L"gif", L"Photos"},
    {L"MNG", L"mng", L"Photos"},
    {L"JNG", L"jng", L"Photos"},
    {L"Motion JPEG", L"mjpeg mjpg", L"Photos"},
    {L"MPO", L"mpo", L"Photos"},
    {L"AVIF", L"avif avifs", L"Photos"},
    {L"HEIC", L"heic heif hif heics heifs", L"Photos"},
    {L"JPEG XL", L"jxl", L"Photos"},
    {L"TIFF", L"tif tiff", L"Photos"},
    {L"JPEG XR", L"jxr wdp hdp", L"Photos"},
    {L"JPEG 2000", L"jp2 j2k j2c jpc", L"Photos"},
    {L"BMP", L"bmp dib", L"Windows images and icons"},
    {L"ICO", L"ico", L"Windows images and icons"},
    {L"CUR", L"cur", L"Windows images and icons"},
    {L"ANI", L"ani", L"Windows images and icons"},
    {L"ICNS", L"icns", L"Windows images and icons"},
    {L"SVG", L"svg svgz", L"Artwork"},
    {L"Lottie", L"lot lottie", L"Artwork"},
    {L"Telegram sticker", L"tgs", L"Artwork"},
    {L"PSD", L"psd psb", L"Artwork"},
    {L"GIMP", L"xcf", L"Artwork"},
    {L"Krita", L"kra", L"Artwork"},
    {L"OpenRaster", L"ora", L"Artwork"},
    {L"DDS", L"dds", L"Artwork"},
    {L"TGA", L"tga targa", L"Artwork"},
    {L"QOI", L"qoi", L"Artwork"},
    {L"OpenEXR", L"exr", L"High dynamic range"},
    {L"HDR", L"hdr rgbe", L"High dynamic range"},
    {L"PFM", L"pfm", L"High dynamic range"},
    {L"PBM", L"pbm", L"Portable maps"},
    {L"PGM", L"pgm", L"Portable maps"},
    {L"PPM", L"ppm", L"Portable maps"},
    {L"PNM", L"pnm", L"Portable maps"},
    {L"PAM", L"pam", L"Portable maps"},
    {L"PCX", L"pcx", L"Other images"},
    {L"XBM", L"xbm", L"Other images"},
    {L"XPM", L"xpm", L"Other images"},
    {L"SGI", L"sgi rgb rgba bw", L"Other images"},
    {L"SUN", L"ras sun", L"Other images"},
    {L"Farbfeld", L"ff farbfeld", L"Other images"},
    {L"Camera RAW", L"dng 3fr arw cr2 cr3 crw dcr erf fff iiq kdc mdc mos mrw nef nrw orf ori pef raf raw rw2 rwl sr2 srf srw", L"Camera images"},
    {L"Embedded JPEG preview", L"cam x3f", L"Camera images"},
};

template<class Visit>
void forEachExtension(const FileType& type, Visit visit) {
    auto names=type.extensions;
    while (!names.empty()) {
        auto end=names.find(L' ');
        visit(names.substr(0,end));
        if (end==names.npos) break;
        names.remove_prefix(end+1);
    }
}
} // namespace iv
