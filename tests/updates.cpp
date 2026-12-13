// Exercise the same parser, downloader and installer staging path as Settings.
// Network and signed builds are opt-in. Only --handoff, in the disposable
// test folder, can start setup. Suppress its UI and the final relaunch here.
#include <windows.h>
#include <string>
static BOOL hiddenSetup(LPCWSTR image,LPWSTR command,LPSECURITY_ATTRIBUTES pa,LPSECURITY_ATTRIBUTES ta,
                        BOOL inherit,DWORD flags,LPVOID env,LPCWSTR dir,LPSTARTUPINFOW startup,LPPROCESS_INFORMATION pi) {
    std::wstring line(command);
    if (line.find(L"/IVUPDATE=portable ")==std::wstring::npos) return FALSE;
    line+=L" /VERYSILENT /SUPPRESSMSGBOXES /IVNORELAUNCH=1";
    startup->dwFlags|=STARTF_USESHOWWINDOW;
    startup->wShowWindow=SW_HIDE;
    return CreateProcessW(image,line.data(),pa,ta,inherit,flags,env,dir,startup,pi);
}
#define CreateProcessW hiddenSetup
#include "../src/update.cpp"
#undef CreateProcessW
#include <cstdio>
#include <iostream>

namespace {
using namespace iv::update;
int errors{};
#define EXPECT(test) do { if (!(test)) {++errors; std::printf("FAILED line %d: %s\n",__LINE__,#test);} } while(false)
const Version older{{1,1,0,0}}, current{{1,2,0,0}};
std::atomic<uint64_t> serial{1};

void basics() {
    EXPECT(installedVersion().has_value());
    EXPECT(parseVersion("1.2.0")==current);
    EXPECT(parseVersion("1.2.0.0")==current);
    EXPECT(parseVersion("1.3.0.0")>current);
    EXPECT(Release{*parseVersion("1.3.0.0")}.name()==L"ImageViewer-1.3.0.0-Setup-x64.exe");
    EXPECT(Release{*parseVersion("1.3.0")}.name()==L"ImageViewer-1.3.0-Setup-x64.exe");
    EXPECT(parseVersion("1.10.0")>parseVersion("1.9.99"));
    EXPECT(parseVersion("1.2.0.1")>current);
    EXPECT(parseVersion("65535.65535.65535.65535").has_value());
    EXPECT(parseVersion("1.2.0.1")->text()==L"1.2.0.1");
    for (auto s:{"","0","1.2","1..2","01.1.3","1.2.03","1.2.3.4.5","1.2.3."," 1.2.3","1.2.3-beta",
                 "1.2.-1","1.2.+4","1.2.65536","4294967296.2.3","1.2.3/../a","1.2.3\n"}) EXPECT(!parseVersion(s));
    EXPECT(!verifyManifest(""));
    EXPECT(!verifyManifest(std::string(385,'a')));
    EXPECT(!verifyManifest("ImageViewer-Windows-x64-v1\n1.9.0\n100\nxyz\nxyz\n"));
    EXPECT(run({current},serial,2).state==State::cancelled);
    EXPECT(run({current,L".build\\missing-imageviewer-package.ivupdate"},serial,1).state==State::fileError);
    Bytes data;
    EXPECT(download({serial,2},L"ImageViewer.update",maxHeader,data)==State::cancelled);
    for (auto name:{L"",L"../x",L"file\\x",L"..",L"https://example.invalid",L"file?param"}) {
        EXPECT(download({serial,1},name,maxHeader,data)==State::invalid);
    }
    auto unavailable=[](Ticket,const std::wstring&,size_t,Bytes&){return State::connection;};
    auto bad=[](Ticket,const std::wstring&,size_t,Bytes& bytes){bytes={1,2,3};return State::ready;};
    EXPECT(requestUpdate({current},{serial,1},unavailable).state==State::connection);
    EXPECT(requestUpdate({current},{serial,1},bad).state==State::invalid);
    std::puts("Checked numeric versions, invalid paths, malformed input, missing files, network errors and cancellation.");
}

void signedPackage() {
    auto version=installedVersion();
    if (!version) { ++errors; return; }
    std::ifstream manifest("ImageViewer.update",std::ios::binary);
    std::string body((std::istreambuf_iterator<char>(manifest)),{});
    auto release=verifyManifest(body);
    EXPECT(release && release->version==version);
    if (!release) return;
    EXPECT(!verifyManifest(body+"\n"));
    EXPECT(!verifyManifest(body.substr(0,body.size()-1)));
    for (size_t pos=0;pos<body.size();++pos) {
        auto changed=body;
        changed[pos]=changed[pos]=='0'?'1':'0';
        EXPECT(!verifyManifest(changed));
    }
    auto bundle=L"ImageViewer-"+release->version.text()+L".ivupdate";
    EXPECT(run({*version,bundle},serial,1).state==State::current);
    EXPECT(run({Version{{65535,65535,65535,65535}},bundle},serial,1).state==State::current);
    Request check{older,bundle};
    auto result=run(check,serial,1);
    EXPECT(result.state==State::available && result.offer.release.version==*version);
    if (result.state!=State::available) return;
    check.install=result.offer;
    EXPECT(run(check,serial,2).state==State::cancelled);
    auto install=run(check,serial,1);
    EXPECT(install.state==State::ready && install.installer);
    if (install.installer) {
        auto path=install.installer->path;
        EXPECT(fileVersion(path)==*version);
        EXPECT(!DeleteFileW(path.c_str()) && GetLastError()==ERROR_SHARING_VIOLATION);
        install.installer.reset();
        EXPECT(!std::filesystem::exists(path));
    }
    check.install->release.digest[0]^=1;
    EXPECT(run(check,serial,1).state==State::invalid);
    std::ifstream source(std::filesystem::path(bundle),std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(source)),{});
    if (bytes.size()<=body.size()) { ++errors; return; }
    std::filesystem::path damaged=L".build\\tampered-"+std::to_wstring(GetCurrentProcessId())+L".ivupdate";
    EXPECT(!std::filesystem::exists(damaged));
    if (std::filesystem::exists(damaged)) return;
    auto save=[&] { std::ofstream out(damaged,std::ios::binary); out.write(bytes.data(),bytes.size()); EXPECT(bool(out)); };
    bytes.back()^=1;
    save();
    Request corrupted{older,damaged.wstring()};
    auto offer=run(corrupted,serial,1);
    EXPECT(offer.state==State::available);
    corrupted.install=offer.offer;
    EXPECT(run(corrupted,serial,1).state==State::invalid);
    bytes[body.size()-2]^=1; save();
    EXPECT(run(corrupted,serial,1).state==State::invalid);
    bytes[body.size()-2]^=1; bytes+='a'; save();
    EXPECT(run(corrupted,serial,1).state==State::invalid);
    bytes.resize(bytes.size()-2); save();
    EXPECT(run(corrupted,serial,1).state==State::invalid);
    EXPECT(std::filesystem::remove(damaged));
    std::puts("Checked signed offer, upgrade and downgrade decisions, staged setup lock, altered metadata, payload and length.");
}

void snapshot(bool handoff) {
    auto version=installedVersion();
    if (!version) { ++errors; return; }
    Ticket ticket{serial,1};
    static int requests=0;
    requests=0;
    auto local=[](Ticket t,const std::wstring& name,size_t limit,Bytes& bytes) {
        if (t.cancelled()) return State::cancelled;
        ++requests;
        std::ifstream input(std::filesystem::path(name),std::ios::binary);
        if (!input) return State::connection;
        bytes.assign(std::istreambuf_iterator<char>(input),{});
        return bytes.size()>limit?State::invalid:State::ready;
    };
    EXPECT(requestUpdate({*version},ticket,local).state==State::current);
    auto offer=requestUpdate({older},ticket,local);
    EXPECT(offer.state==State::available && offer.offer.release.version==*version);
    EXPECT(requests==2);
    if (offer.state!=State::available) return;
    auto applied=requestUpdate({older,{},offer.offer},ticket,local);
    EXPECT(requests==3);
    EXPECT(applied.state==State::ready && applied.installer);
    if (applied.installer) EXPECT(fileVersion(applied.installer->path)==version);
    if (handoff) {
        auto dir=modulePath().parent_path();
        if (!dir.filename().wstring().starts_with(L"update portable ") ||
            !std::filesystem::equivalent(dir.parent_path(),L".build") ||
            !std::filesystem::exists(dir/L"keep.txt") || !applied.installer || errors) { ++errors; return; }
        EXPECT(launch(*applied.installer));
    } else std::puts("Simulated a newer signed release and verified its staged installer without launching it.");
}

void live(bool download) {
    auto version=installedVersion();
    if (!version) { ++errors; return; }
    auto result=run({*version},serial,1);
    std::printf("Public HTTPS state %d (0 = current, 1 = newer signed release).\n",int(result.state));
    EXPECT(result.state==State::current || result.state==State::available);
    if (download) {
        auto next=run({older},serial,1);
        EXPECT(next.state==State::available);
        if (next.state!=State::available) return;
        auto staged=run({older,{},next.offer},serial,1);
        EXPECT(staged.state==State::ready && staged.installer);
        if (staged.installer) EXPECT(fileVersion(staged.installer->path)==next.offer.release.version);
        std::printf("Read and verified %u bytes from the anonymous HTTPS update channel. No launch.\n",next.offer.release.size);
    }
}
}
int wmain(int argc,wchar_t** argv) {
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    basics();
    for (int i=1;i<argc;++i) {
        std::wstring_view arg(argv[i]);
        if (arg==L"--signed") signedPackage();
        else if (arg==L"--snapshot" || arg==L"--handoff") snapshot(arg==L"--handoff");
        else if (arg==L"--live" || arg==L"--live-download") live(arg==L"--live-download");
        else ++errors;
    }
    CoUninitialize();
    std::printf("Update checks finished with %d failure(s).\n",errors);
    return errors?1:0;
}
