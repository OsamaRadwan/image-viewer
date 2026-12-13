#include "update.hpp"
#include <filesystem>
#include "../assets/update_key.h"
#include <windows.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <charconv>
#include <fstream>

namespace iv::update {
namespace fs=std::filesystem;
namespace {
using std::wstring;
using std::string_view;
constexpr uint32_t maxSetup=128*1024*1024;
constexpr size_t maxHeader=384;
constexpr string_view header="ImageViewer-Windows-x64-v1";
constexpr wchar_t manifestName[]=L"ImageViewer.update";
constexpr wchar_t uninstallKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\"
                                   L"{2DFB3518-EF85-4F29-9B8D-EEE016D83563}_is1";

bool decimal(string_view s,uint32_t& n) {
    if (s.empty() || (s.size()>1 && s.front()=='0')) return false;
    auto end=s.data()+s.size();
    auto [ptr,ec]=std::from_chars(s.data(),end,n);
    return ec==std::errc{} && ptr==end;
}
template<size_t N>
bool hex(string_view text,std::array<unsigned char,N>& bytes) {
    if (text.size()!=2*N) return false;
    auto nibble=[](char c){return c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:-1;};
    for (size_t i=0;i<N;++i) {
        int a=nibble(text[2*i]), b=nibble(text[2*i+1]);
        if (a<0 || b<0) return false;
        bytes[i]=static_cast<unsigned char>(16*a+b);
    }
    return true;
}
using Digest=std::array<unsigned char,32>;
bool sha256(const void* data,size_t length,Digest& digest) {
    BCRYPT_ALG_HANDLE provider{};
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0))) return false;
    auto status=BCryptHash(provider,nullptr,0,static_cast<PUCHAR>(const_cast<void*>(data)),
                           ULONG(length),digest.data(),ULONG(digest.size()));
    BCryptCloseAlgorithmProvider(provider,0);
    return BCRYPT_SUCCESS(status);
}
bool verify(string_view body,string_view signature) {
    std::array<unsigned char,72> key{};
    std::array<unsigned char,64> sig{};
    Digest digest{};
    if (!hex(updatePublicKey,key) || !hex(signature,sig) || !sha256(body.data(),body.size(),digest)) return false;
    BCRYPT_ALG_HANDLE provider{};
    BCRYPT_KEY_HANDLE handle{};
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&provider,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0))) return false;
    bool ok=BCRYPT_SUCCESS(BCryptImportKeyPair(provider,nullptr,BCRYPT_ECCPUBLIC_BLOB,&handle,key.data(),
                                               ULONG(key.size()),0)) &&
            BCRYPT_SUCCESS(BCryptVerifySignature(handle,nullptr,digest.data(),ULONG(digest.size()),sig.data(),
                                                ULONG(sig.size()),0));
    if (handle) BCryptDestroyKey(handle);
    BCryptCloseAlgorithmProvider(provider,0);
    return ok;
}

fs::path modulePath() {
    wstring path(32768,L'\0');
    auto n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if (!n || n>=path.size()) return {};
    path.resize(n);
    return path;
}
std::optional<Version> fileVersion(const fs::path& file) {
    DWORD ignored{};
    auto size=GetFileVersionInfoSizeW(file.c_str(),&ignored);
    if (!size || size>1024*1024) return {};
    Bytes data(size);
    VS_FIXEDFILEINFO* info{};
    UINT n{};
    if (!GetFileVersionInfoW(file.c_str(),0,size,data.data()) ||
        !VerQueryValueW(data.data(),L"\\",reinterpret_cast<void**>(&info),&n) ||
        n<sizeof(*info) || info->dwSignature!=VS_FFI_SIGNATURE) return {};
    return Version{{HIWORD(info->dwProductVersionMS),LOWORD(info->dwProductVersionMS),
                    HIWORD(info->dwProductVersionLS),LOWORD(info->dwProductVersionLS)}};
}
bool registered(const fs::path& directory) {
    wchar_t path[32768]{};
    DWORD length=sizeof(path);
    if (RegGetValueW(HKEY_CURRENT_USER,uninstallKey,L"InstallLocation",RRF_RT_REG_SZ,
                     nullptr,path,&length)!=ERROR_SUCCESS || !path[0]) return false;
    std::error_code ec;
    return fs::equivalent(directory,fs::path(path),ec);
}

Result fromFile(const Request& request,Bytes& data) {
    std::ifstream file(fs::path(request.file),std::ios::binary|std::ios::ate);
    if (!file) return {State::fileError};
    auto size=file.tellg();
    if (size<=0 || size>std::streamoff(maxSetup+maxHeader)) return {State::invalid};
    file.seekg(0);
    std::string text;
    for (unsigned lines=0;lines<5;) {
        char c{};
        if (text.size()>=maxHeader || !file.get(c)) return {State::invalid};
        text+=c;
        if (c=='\n') ++lines;
    }
    auto release=verifyManifest(text);
    if (!release || size!=std::streamoff(text.size()+release->size)) return {State::invalid};
    if (release->version<=request.installed) return {State::current};
    if (request.install) {
        data.resize(release->size);
        if (!file.read(reinterpret_cast<char*>(data.data()),release->size) || file.peek()!=EOF) return {State::fileError};
    }
    return {State::available,{*release,request.file}};
}
} // namespace

std::optional<Version> parseVersion(string_view text) {
    Version result;
    for (size_t i=0;i<result.part.size();++i) {
        auto end=text.find('.');
        uint32_t n{};
        if (!decimal(text.substr(0,end),n) || n>65535) return {};
        result.part[i]=uint16_t(n);
        if (end==string_view::npos) {
            if (i<2) return {};
            result.explicitRevision=i==3;
            return result;
        }
        text.remove_prefix(end+1);
    }
    return {};
}
wstring Version::text() const {
    wstring result;
    for (size_t i=0;i<(explicitRevision || part[3]?4U:3U);++i) {
        if (i) result+=L'.';
        result+=std::to_wstring(part[i]);
    }
    return result;
}
std::optional<Version> installedVersion() { return fileVersion(modulePath()); }
wstring Release::name() const { return L"ImageViewer-"+version.text()+L"-Setup-x64.exe"; }

std::optional<Release> verifyManifest(string_view manifest) {
    if (manifest.empty() || manifest.size()>maxHeader) return {};
    std::array<string_view,5> fields{};
    auto tail=manifest;
    for (auto& field:fields) {
        auto n=tail.find('\n');
        if (n==string_view::npos) return {};
        field=tail.substr(0,n);
        tail.remove_prefix(n+1);
    }
    auto version=parseVersion(fields[1]);
    Release release{};
    if (!tail.empty() || fields[0]!=header || !version || !decimal(fields[2],release.size) ||
        !release.size || release.size>maxSetup || !hex(fields[3],release.digest) ||
        !verify(manifest.substr(0,manifest.size()-fields[4].size()-1),fields[4])) return {};
    release.version=*version;
    return release;
}

// A single cache entry per user. Hold a read-only, non-delete-sharing handle
// from the final on-disk verification until CreateProcess has opened the image.
struct Installer {
    fs::path path;
    HANDLE lock{INVALID_HANDLE_VALUE};
    bool started{};
    ~Installer() {
        if (lock!=INVALID_HANDLE_VALUE) CloseHandle(lock);
        if (!started && !path.empty()) DeleteFileW(path.c_str());
    }
};

namespace {
Result prepare(const Release& release,Bytes& data,Ticket ticket) {
    Digest digest{};
    if (data.size()!=release.size || !sha256(data.data(),data.size(),digest) || digest!=release.digest)
        return {State::invalid};
    if (ticket.cancelled()) return {State::cancelled};
    wchar_t temp[MAX_PATH+1]{};
    auto n=GetTempPathW(MAX_PATH,temp);
    if (!n || n>=MAX_PATH) return {State::writeError};
    auto dir=fs::path(temp)/L"ImageViewer.Native.Updates";
    if (!dir.is_absolute() || (!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) ||
        (GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)) return {State::writeError};
    auto setup=std::make_shared<Installer>();
    auto path=dir/L"ImageViewer-Setup-x64.exe";
    if (!DeleteFileW(path.c_str()) && GetLastError()!=ERROR_FILE_NOT_FOUND) return {State::writeError};
    HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return {State::writeError};
    setup->path=std::move(path);
    DWORD count{};
    bool wrote=WriteFile(file,data.data(),release.size,&count,nullptr) && count==release.size;
    CloseHandle(file);
    if (!wrote) return {State::writeError};
    setup->lock=CreateFileW(setup->path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    LARGE_INTEGER size{};
    if (setup->lock==INVALID_HANDLE_VALUE || !GetFileSizeEx(setup->lock,&size) || size.QuadPart!=release.size ||
        !ReadFile(setup->lock,data.data(),release.size,&count,nullptr) || count!=release.size ||
        !sha256(data.data(),data.size(),digest) || digest!=release.digest ||
        fileVersion(setup->path)!=release.version) return {State::invalid};
    if (ticket.cancelled()) return {State::cancelled};
    return {State::ready,{},std::move(setup)};
}
}

namespace {
using Fetch=decltype(&download);
// The signed manifest fixes both the filename and the exact permitted bytes.
// A different artifact appearing between check and install fails verification.
Result requestUpdate(const Request& request,Ticket ticket,Fetch fetch) try {
    if (ticket.cancelled()) return {State::cancelled};
    Bytes bytes;
    if (!request.install) {
        if (!request.file.empty()) return fromFile(request,bytes);
        auto status=fetch(ticket,manifestName,maxHeader,bytes);
        if (status!=State::ready) return {status};
        if (bytes.empty()) return {State::invalid};
        auto release=verifyManifest({reinterpret_cast<const char*>(bytes.data()),bytes.size()});
        if (!release) return {State::invalid};
        if (release->version<=request.installed) return {State::current};
        return {State::available,{*release,{}}};
    }
    auto& offer=*request.install;
    if (offer.release.version<=request.installed) return {State::current};
    if (offer.file.empty()) {
        auto status=fetch(ticket,offer.release.name(),offer.release.size,bytes);
        if (status!=State::ready) return {status};
    } else {
        if (request.file!=offer.file || request.file.empty()) return {State::invalid};
        auto checked=fromFile(request,bytes);
        if (checked.state!=State::available) return checked;
        if (checked.offer.release.version!=offer.release.version || checked.offer.release.digest!=offer.release.digest)
            return {State::invalid};
    }
    return prepare(offer.release,bytes,ticket);
} catch (...) {
    return {State::fileError};
}

} // namespace

Result run(const Request& request,const std::atomic<uint64_t>& serial,uint64_t id) {
    return requestUpdate(request,{serial,id},download);
}

bool launch(Installer& installer) {
    auto viewer=modulePath();
    auto dir=viewer.parent_path();
    if (!dir.is_absolute() || _wcsicmp(viewer.filename().c_str(),L"ImageViewer.exe") || installer.started ||
        installer.lock==INVALID_HANDLE_VALUE) return false;
    wstring option=registered(dir)?L"installed":L"portable";
    wstring command=L"\""+installer.path.wstring()+L"\" /SP- /SILENT /NORESTART /NOCLOSEAPPLICATIONS "
        L"/NORESTARTAPPLICATIONS /IVUPDATE="+option+L" /IVPID="+std::to_wstring(GetCurrentProcessId())+
        L" /DIR=\""+dir.wstring()+L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(installer.path.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,
                        installer.path.parent_path().c_str(),&startup,&process)) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    installer.started=true;
    return true;
}
} // namespace iv::update
