// Public, firmware-free regression for the physical ROM wizard's Protocol 7 session.
#include "emu98/machine.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace emu98;
namespace {
using Bytes = std::vector<u8>;
using Stage = RomDumperStage;
void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
std::string hex(u32 value, unsigned digits) {
    constexpr std::string_view alphabet = "0123456789ABCDEF";
    std::string result(digits, '0');
    for (auto i = digits; i > 0; --i) {
        result[i - 1] = alphabet[value & 15];
        value >>= 4;
    }
    require(value == 0, "Fixture hexadecimal overflow");
    return result;
}
Bytes wire(u8 kind, u8 subtype, std::span<const u8> payload = {}) {
    const auto sub = hex(subtype, 2);
    Bytes frame{kind, u8(sub[0]), u8(sub[1])};
    if (payload.empty()) {
        frame.push_back('0');
    } else {
        Bytes escaped;
        for (const auto c : payload) {
            if (c < 32 || c == '\\')
                escaped.push_back('\\');
            escaped.push_back(c < 32 ? u8(c + 32) : c);
        }
        const auto header = "1" + hex(u32(escaped.size()), 4);
        frame.insert(frame.end(), header.begin(), header.end());
        frame.insert(frame.end(), escaped.begin(), escaped.end());
    }
    u8 sum = 0;
    for (std::size_t i = 1; i < frame.size(); ++i)
        sum += frame[i];
    const auto checksum = hex(u8(0 - sum), 2);
    frame.insert(frame.end(), checksum.begin(), checksum.end());
    return frame;
}
Bytes fields(u8 kind, u8 subtype, std::string_view data) {
    return wire(kind, subtype, {reinterpret_cast<const u8*>(data.data()), data.size()});
}
Bytes storage(u8 subtype, std::string_view name = {}, u32 size = 0, unsigned overwrite = 0) {
    const auto header =
        hex(overwrite, 2) + "00" + hex(size, 8) + "00" + hex(u32(name.size()), 2) + "00000400";
    return fields(1, subtype, header + std::string(name) + "fls0");
}
Bytes chunk(std::span<const u8> file, unsigned index) {
    const auto count = unsigned((file.size() + 255) / 256);
    const auto header = hex(count, 4) + hex(index, 4);
    Bytes payload(header.begin(), header.end());
    const auto offset = std::size_t(index - 1) * 256;
    const auto bytes = file.subspan(offset, std::min<std::size_t>(256, file.size() - offset));
    payload.insert(payload.end(), bytes.begin(), bytes.end());
    return wire(2, 0x45, payload);
}
constexpr std::string_view filename = "E98DUMP.G1A";
class ScriptedHost final : public Protocol7Host {
  public:
    void exchange(Bytes request, Bytes reply) {
        script_.emplace_back(std::move(request), std::move(reply));
    }
    void done() const {
        require(next_ == script_.size() && offset_ == pending_.size(), "Incomplete script");
    }

  private:
    std::vector<std::pair<Bytes, Bytes>> script_;
    std::size_t next_ = 0, offset_ = 0;
    Bytes pending_;
    bool active_ = false;
    bool active() const override {
        return active_;
    }
    void set_active(bool value) override {
        active_ = value;
    }
    void send(std::span<const u8> data, unsigned) override {
        require(offset_ == pending_.size() && next_ < script_.size(), "Unexpected command");
        const auto& [request, reply] = script_[next_++];
        require(std::ranges::equal(data, request), "Incorrect command or overwrite flag");
        pending_ = reply;
        offset_ = 0;
    }
    Bytes packet(unsigned) override {
        require(offset_ < pending_.size(), "Unexpected receive");
        // Fragment headers, checksums and payloads, not just on USB packet boundaries.
        const auto count = std::min<std::size_t>(7, pending_.size() - offset_);
        const auto bytes = std::span(pending_).subspan(offset_, count);
        offset_ += count;
        return {bytes.begin(), bytes.end()};
    }
};
Bytes addin_fixture() {
    Bytes result(0x410, 0x5c);
    constexpr std::array<u8, 14> magic = {'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                          'r', 0xf3, 0,   0x10, 0,   0x10, 0};
    for (std::size_t i = 0; i < magic.size(); ++i)
        result[i] = u8(~magic[i]);
    const u32 length = ~u32(result.size());
    for (unsigned i = 0; i < 4; ++i)
        result[0x10 + i] = u8(length >> (24 - 8 * i));
    return result;
}
void handshake(ScriptedHost& host) {
    host.exchange(wire(5, 0), wire(6, 0));
    host.start();
}
void identify(ScriptedHost& host, std::string_view id = "Gy362007",
              std::string_view capacity = "00004096") {
    std::string info(164, '0');
    info.replace(0, 8, id);
    info.replace(32, 8, capacity);
    host.exchange(wire(1, 1), fields(6, 2, info));
}
void catalog(ScriptedHost& host, std::string_view name = {}, u32 size = 0) {
    host.exchange(storage(0x4d), wire(6, 0));
    host.exchange(wire(3, 0), name.empty() ? wire(3, 0) : storage(0x4e, name, size));
    if (!name.empty())
        host.exchange(wire(6, 0), wire(3, 0));
}
void free_space(ScriptedHost& host, u32 size) {
    host.exchange(storage(0x4b), wire(6, 0));
    host.exchange(wire(3, 0), storage(0x4c, {}, size));
    host.exchange(wire(6, 0), wire(3, 0));
}
void upload(ScriptedHost& host, std::span<const u8> file) {
    // OW=01 means terminate if the file exists, never overwrite or prompt.
    host.exchange(storage(0x45, filename, u32(file.size()), 1), wire(6, 0));
    for (unsigned i = 1; i <= (file.size() + 255) / 256; ++i)
        host.exchange(chunk(file, i), wire(6, 0));
}
void download(ScriptedHost& host, std::span<const u8> file) {
    host.exchange(storage(0x44, filename), wire(6, 0));
    host.exchange(wire(3, 0), storage(0x45, filename, u32(file.size())));
    for (unsigned i = 1; i <= (file.size() + 255) / 256; ++i)
        host.exchange(wire(6, 0), chunk(file, i));
    host.exchange(wire(6, 0), wire(3, 0));
}
void finish(ScriptedHost& host) {
    host.exchange(wire(0x18, 0), wire(6, 0));
    host.end();
    host.done();
}
void rejected(ScriptedHost& host, std::span<const u8> file, std::string_view reason) {
    try {
        host.prepare_rom_dumper(file);
    } catch (const Fault& error) {
        require(std::string_view(error.what()).find(reason) != std::string_view::npos,
                "Unexpected rejection reason");
        host.done();
        return;
    }
    throw std::runtime_error("Expected acquisition rejection");
}
void tests() {
    const auto addin = addin_fixture();
    auto different = addin;
    different.back() ^= 1;
    std::vector<Stage> stages;
    const auto observe = [&](Stage stage) { stages.push_back(stage); };
    ScriptedHost fresh;
    handshake(fresh);
    identify(fresh);
    catalog(fresh);
    free_space(fresh, u32(addin.size()));
    upload(fresh, addin);
    download(fresh, addin);
    std::vector<std::pair<std::size_t, std::size_t>> counts;
    const auto family =
        fresh.prepare_rom_dumper(addin, observe, [&](std::size_t done, std::size_t total) {
            counts.emplace_back(done, total);
        });
    require(family == "Gy362007", "Validated DataTrans family returned after upload");
    std::vector<std::pair<std::size_t, std::size_t>> expected_counts;
    for (unsigned pass = 0; pass < 2; ++pass) {
        expected_counts.emplace_back(0, addin.size());
        for (std::size_t done = 256; done < addin.size(); done += 256)
            expected_counts.emplace_back(done, addin.size());
        expected_counts.emplace_back(addin.size(), addin.size());
    }
    require(counts == expected_counts, "Acknowledged upload and readback byte progress");
    require(stages == std::vector{Stage::checking, Stage::installing, Stage::verifying},
            "Fresh installation stage order");
    finish(fresh);

    ScriptedHost reuse;
    handshake(reuse);
    identify(reuse, "Gy36300F");
    catalog(reuse, filename, u32(addin.size()));
    download(reuse, addin);
    stages.clear();
    require(reuse.prepare_rom_dumper(addin, observe) == "Gy36300F",
            "Validated DataTrans family returned on reuse");
    require(stages == std::vector{Stage::checking, Stage::verifying}, "Reuse avoids a write");
    finish(reuse);

    ScriptedHost invalid;
    handshake(invalid);
    rejected(invalid, std::span(addin).first(12), "invalid G1A size");
    ScriptedHost unsupported;
    handshake(unsupported);
    identify(unsupported, "Gy350000");
    rejected(unsupported, addin, "requires a supported 4 MiB calculator");
    ScriptedHost wrong_size;
    handshake(wrong_size);
    identify(wrong_size, "Gy362007", "00002048");
    rejected(wrong_size, addin, "requires a supported 4 MiB calculator");
    ScriptedHost conflict;
    handshake(conflict);
    identify(conflict);
    catalog(conflict, "e98dump.g1a", u32(addin.size()));
    rejected(conflict, addin, "already exists");
    ScriptedHost different_content;
    handshake(different_content);
    identify(different_content);
    catalog(different_content, filename, u32(addin.size()));
    download(different_content, different);
    rejected(different_content, addin, "already exists");
    ScriptedHost full;
    handshake(full);
    identify(full);
    catalog(full);
    free_space(full, u32(addin.size() - 1));
    rejected(full, addin, "Not enough calculator storage");
    ScriptedHost bad_readback;
    handshake(bad_readback);
    identify(bad_readback);
    catalog(bad_readback);
    free_space(bad_readback, u32(addin.size()));
    upload(bad_readback, addin);
    download(bad_readback, different);
    rejected(bad_readback, addin, "transfer failed");
    ScriptedHost cleanup;
    handshake(cleanup);
    identify(cleanup);
    catalog(cleanup, filename, u32(addin.size()));
    download(cleanup, addin);
    cleanup.exchange(storage(0x46, filename), wire(6, 0));
    catalog(cleanup);
    require(cleanup.remove_rom_dumper(addin), "Exact companion removed");
    finish(cleanup);

    ScriptedHost absent;
    handshake(absent);
    identify(absent);
    catalog(absent);
    require(!absent.remove_rom_dumper(addin), "Absent companion needs no deletion");
    finish(absent);

    ScriptedHost cleanup_conflict;
    handshake(cleanup_conflict);
    identify(cleanup_conflict);
    catalog(cleanup_conflict, filename, u32(addin.size()));
    download(cleanup_conflict, different);
    bool refused = false;
    try {
        cleanup_conflict.remove_rom_dumper(addin);
    } catch (const Fault&) {
        refused = true;
    }
    require(refused, "Different companion must not be deleted");
    cleanup_conflict.done();

    ScriptedHost corrupt;
    handshake(corrupt);
    auto broken = fields(6, 2, std::string(164, '0'));
    broken.back() = broken.back() == '0' ? '1' : '0';
    corrupt.exchange(wire(1, 1), std::move(broken));
    rejected(corrupt, addin, "checksum mismatch");
}
} // namespace
int main() {
    try {
        tests();
        std::cout << "Protocol 7 ROM wizard: 13 scripted scenarios passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
