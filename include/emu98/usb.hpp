#pragma once
#include <array>
#include <cstdint>
#include <exception>
#include <cstddef>
#include <span>
#include <string>
#include <vector>
namespace emu98 {
class Machine;
class SnapshotCodec;
struct UsbNak : std::exception {
    const char* what() const noexcept override {
        return "virtual USB NAK";
    }
};
struct UsbEntry {
    std::string directory, name;
    std::uint32_t size = 0;
};
// In-process USB function controller. This does not touch any host USB bus.
class UsbController {
  public:
    static constexpr std::uint32_t base = 0xa4d80000;
    std::uint32_t read(std::uint32_t offset, unsigned width);
    void write(std::uint32_t offset, unsigned width, std::uint32_t value);
    void connect(bool on);
    bool attached() const {
        return attached_;
    }
    bool ready() const;
    bool irq() const;
    bool active() const {
        return active_;
    }
    void reset_bus();
    void setup(std::uint8_t bm, std::uint8_t req, std::uint16_t value, std::uint16_t index,
               std::uint16_t length);
    std::vector<std::uint8_t> take_in(unsigned pipe);
    void bulk_out(std::uint8_t endpoint, std::span<const std::uint8_t> data);
    void control_read_status();
    void finish_read_status();
    void control_write_status();

  private:
    friend class UsbHost;
    friend class SnapshotCodec;
    struct Pipe {
        std::uint16_t cfg = 0, buf = 0, maxp = 0, peri = 0, ctr = 0;
        std::vector<std::uint8_t> tx, rx;
        bool valid = false;
    };
    std::array<Pipe, 10> pipes_{};
    std::array<std::uint16_t, 128> regs_{};
    bool attached_ = false, active_ = false, control_complete_ = false;
    std::uint16_t flags_ = 0, state_ = 0, stage_ = 0, speed_ = 0, config_ = 0;
    std::uint64_t control_bytes_ = 0;
    std::uint16_t summary() const;
    Pipe& fifo(std::uint32_t sel);
    Pipe& window();
    std::uint32_t fifo_read(std::uint32_t sel, unsigned width);
    void fifo_write(std::uint32_t sel, unsigned width, std::uint32_t value);
    void ctr(Pipe& p, std::uint16_t v, bool dcp);
};
// Bounded logical host for native DataTrans / Protocol 7. Public paths are
// guest fls0 names only, never host paths. No direct Bfile or ROM access.
class UsbHost {
  public:
    UsbHost(Machine& machine, UsbController& controller) : m_(machine), u_(controller) {}
    void enumerate();
    // Read-only Bootcode information exchange. Returns protocol version only;
    // device identifiers and user fields are deliberately not exported.
    std::string recovery_protocol();
    void end();
    void mkdir(const std::string& name);
    void remove_file(const std::string& path);
    void remove_empty_directory(const std::string& name);
    void put(const std::string& name, std::span<const std::uint8_t> data);
    std::vector<std::uint8_t> get(const std::string& name);
    std::vector<UsbEntry> list();
    std::uint32_t free_bytes();

  private:
    Machine& m_;
    UsbController& u_;
    void run(std::uint64_t cycles);
    std::vector<std::uint8_t> control_read(std::uint8_t req, std::uint16_t value,
                                           std::uint16_t length);
    void control_write(std::uint8_t bm, std::uint8_t req, std::uint16_t value);
    void send(std::span<const std::uint8_t> data, unsigned delay = 20000);
    std::vector<std::uint8_t> packet(unsigned poll);
    std::vector<std::uint8_t> frame(unsigned poll = 10000);
    void expect(std::uint8_t kind, std::uint8_t sub = 0);
    void require_active();
};
} // namespace emu98
