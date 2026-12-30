#pragma once
#include <array>
#include <cstdint>
#include <exception>
#include <cstddef>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <utility>
namespace emu98 {
class Machine;
struct RomCapture;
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
    explicit UsbController(bool byte_controller = false) : byte_controller_(byte_controller) {
        if (byte_controller_)
            regs_[0x48 / 2] = 7;
    }
    static constexpr std::uint32_t base = 0xa4d80000;
    std::uint32_t read(std::uint32_t offset, unsigned width);
    void write(std::uint32_t offset, unsigned width, std::uint32_t value);
    void connect(bool on);
    void power_off();
    bool attached() const {
        return attached_;
    }
    bool ready() const;
    bool irq() const;
    bool irq_secondary() const;
    bool byte_controller() const noexcept {
        return byte_controller_;
    }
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
    friend class UsbMassStorageHost;
    friend class SnapshotCodec;
    struct Pipe {
        std::uint16_t cfg = 0, buf = 0, maxp = 0, peri = 0, ctr = 0;
        std::vector<std::uint8_t> tx, rx;
        bool valid = false;
    };
    // The byte controller reuses the serialized endpoint buffers, but its
    // register layout and packet state are independent of the pipe controller.
    bool byte_controller_ = false;
    std::uint32_t byte_read(std::uint32_t offset, unsigned width);
    void byte_write(std::uint32_t offset, unsigned width, std::uint32_t value);
    std::uint16_t byte_flags0() const;
    std::uint16_t byte_flags1() const;
    std::vector<std::uint8_t> byte_take_in(unsigned pipe);
    void byte_bulk_out(std::uint8_t endpoint, std::span<const std::uint8_t> data);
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
enum class RomDumperStage : std::uint8_t { checking, installing, verifying };
// Transport-independent Protocol 7 file session, shared by virtual and physical USB.
// Only ordinary file operations are exposed; no OS-update or execution commands.
class Protocol7Host {
  public:
    virtual ~Protocol7Host() = default;
    void start();
    void end();
    void mkdir(const std::string& name);
    void remove_file(const std::string& path);
    void remove_empty_directory(const std::string& name);
    using TransferProgress = std::function<void(std::size_t, std::size_t)>;
    void put(const std::string& name, std::span<const std::uint8_t> data,
             const TransferProgress& progress = {});
    std::vector<std::uint8_t> get(const std::string& name, const TransferProgress& progress = {});
    std::vector<UsbEntry> list();
    std::uint32_t free_bytes();
    void optimize_storage();
    // Upload or reuse the bundled add-in, after identifying a supported 4 MiB fx-9860 family
    // device. Never overwrite a different existing file or enter the firmware updater. Returns the
    // non-unique, validated device family ID (not a serial number).
    std::string prepare_rom_dumper(std::span<const std::uint8_t> addin,
                                   const std::function<void(RomDumperStage)>& observe = {},
                                   const TransferProgress& progress = {});
    // Delete only the exact companion on a verified supported DataTrans device.
    // The caller must obtain explicit consent after saving the ROM.
    bool remove_rom_dumper(std::span<const std::uint8_t> addin);

  protected:
    virtual bool active() const = 0;
    virtual void set_active(bool value) = 0;
    virtual void send(std::span<const std::uint8_t> data, unsigned delay = 20000) = 0;
    virtual std::vector<std::uint8_t> packet(unsigned poll) = 0;
    std::vector<std::uint8_t> frame(unsigned poll = 10000);
    void expect(std::uint8_t kind, std::uint8_t sub = 0);
    void require_active();
    void send_payload(std::uint8_t command, std::span<const std::uint8_t> data,
                      const TransferProgress& progress);
    std::vector<std::uint8_t> receive_payload(std::uint8_t command, std::size_t size,
                                              const TransferProgress& progress);
    std::string require_rom_dumper_device();
};

class UsbHost final : public Protocol7Host {
  public:
    UsbHost(Machine& machine, UsbController& controller) : m_(machine), u_(controller) {}
    void enumerate(bool start_protocol = true);
    // GII virtual LINK. Preserve the archive record type on the wire.
    void delete_main_record(std::string_view folder, std::string_view name, u8 kind);
    void put_main_record(std::string_view folder, std::string_view name, u8 kind,
                         std::span<const std::uint8_t> data);
    void set_cancel_check(std::function<bool()> check) {
        cancel_ = std::move(check);
    }
    RomCapture capture_rom_native(const std::function<void(std::size_t)>& progress = {});
    // Read-only Bootcode information exchange. Returns protocol version only;
    // device identifiers and user fields are deliberately not exported.
    std::string recovery_protocol();

  private:
    Machine& m_;
    UsbController& u_;
    std::function<bool()> cancel_;
    bool active() const override {
        return u_.active_;
    }
    void set_active(bool value) override {
        u_.active_ = value;
    }
    void run(std::uint64_t cycles);
    std::vector<std::uint8_t> control_read(std::uint8_t req, std::uint16_t value,
                                           std::uint16_t length);
    void control_write(std::uint8_t bm, std::uint8_t req, std::uint16_t value);
    void send(std::span<const std::uint8_t> data, unsigned delay = 20000) override;
    std::vector<std::uint8_t> packet(unsigned poll) override;
};
// Native USB Mass Storage, SCSI transparent command set, Bulk-Only Transport.
// This host operates only on a virtual controller, never a physical USB device.
class UsbMassStorageHost {
  public:
    UsbMassStorageHost(Machine& machine, UsbController& controller);
    void enumerate();
    std::uint32_t blocks() const noexcept {
        return blocks_;
    }
    std::vector<std::uint8_t> read_blocks(std::uint32_t lba, unsigned count);
    void write_block(std::uint32_t lba, std::span<const std::uint8_t> bytes);
    // A native START STOP UNIT can remove the pull-up before its CSW arrives.
    // Callers must verify the persisted volume or the updated RAM after detach.
    void eject();
    std::vector<std::uint8_t>
    read_volume(const std::function<void(std::size_t, std::size_t)>& progress = {});

  private:
    Machine& m_;
    UsbController& u_;
    std::uint64_t exception_baseline_;
    std::uint32_t tag_ = 0, blocks_ = 0;
    unsigned in_pipe_ = 0;
    std::uint8_t out_endpoint_ = 0;
    void run(std::uint64_t cycles);
    std::vector<std::uint8_t> control_read(std::uint8_t bm, std::uint8_t request,
                                           std::uint16_t value, std::uint16_t index,
                                           std::uint16_t length);
    void control_write(std::uint8_t request, std::uint16_t value);
    std::vector<std::uint8_t> packet(unsigned pipe);
    void send(std::span<const std::uint8_t> data);
    std::vector<std::uint8_t> command(std::span<const std::uint8_t> cdb, std::uint32_t bytes,
                                      std::span<const std::uint8_t> outgoing = {});
};
} // namespace emu98
