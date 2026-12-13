#pragma once
#include <array>
#include <atomic>
#include <compare>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iv::update {

struct Version {
    std::array<uint16_t,4> part{};
    // A trailing .0 matters to the signed filename, not version ordering.
    bool explicitRevision{};
    auto operator<=>(const Version& other) const { return part<=>other.part; }
    bool operator==(const Version& other) const { return part==other.part; }
    std::wstring text() const;
};
std::optional<Version> parseVersion(std::string_view text);
std::optional<Version> installedVersion();

using Bytes = std::vector<unsigned char>;
struct Release {
    Version version;
    uint32_t size{};
    std::array<unsigned char,32> digest{};
    std::wstring name() const;
};
std::optional<Release> verifyManifest(std::string_view manifest);

struct Ticket {
    const std::atomic<uint64_t>& serial;
    uint64_t id;
    bool cancelled() const { return serial.load()!=id; }
};

// A check returns an offer, never an executable. The second request needs a
// deliberate click and must still match the offer even if the source changes.
struct Installer;
struct Offer {
    Release release;
    std::wstring file;
};
struct Request {
    Version installed;
    std::wstring file;
    std::optional<Offer> install;
};
enum class State { current, available, ready, cancelled, connection, invalid, fileError, writeError };
struct Result {
    State state;
    Offer offer{};
    std::shared_ptr<Installer> installer;
};
Result run(const Request& request, const std::atomic<uint64_t>& serial, uint64_t id);
State download(Ticket ticket,const std::wstring& name,size_t limit,Bytes& data);
bool launch(Installer& installer);

} // namespace iv::update
