#pragma once
#include "emu98/machine.hpp"
#include "emu98/snapshot.hpp"

namespace emu98 {
struct StorageCatalog {
    std::vector<UsbEntry> entries;
    u32 free_bytes = 0;
};
// Frontend-neutral ownership and lifecycle. Access is serialized by the caller.
// Machine state and virtual flash never alias a host file.
class Session {
  public:
    Session() = default;
    explicit Session(std::unique_ptr<Machine> machine);
    Session(std::unique_ptr<Machine> machine, std::span<const u8> baseline);
    bool loaded() const noexcept {
        return machine_ != nullptr;
    }
    Machine& machine();
    const Machine& machine() const;

    // Open a new baseline; replacing a live session is a caller decision.
    void replace(std::unique_ptr<Machine> machine);
    void restart(std::optional<CutOutcome> cut = std::nullopt);
    void run(u64 cycles);
    // Execute one scheduler-cycle budget, bypassing and then restoring the
    // breakpoint. A delayed branch may execute its slot in the same step.
    void step_cycle();
    std::vector<u8> read_array(u32 address, std::size_t count) const;
    bool flash_modified() const;
    void mark_flash_saved();

    // Snapshots require the same original flash baseline and supported profile.
    // Restore is transactional; fork creates an independent running-state copy.
    std::vector<u8> save_snapshot() const;
    void load_snapshot(std::span<const u8> bytes);
    Session fork() const;
    std::string baseline_digest() const;
    RomIdentity baseline_identity() const;

    // Stage and verify on a disposable copy, then cold boot the result.
    // Currently restricted to the validated Bfile ABI, compatibility NOR and
    // no attached virtual devices. Failure leaves the entire session intact.
    void import_storage(std::span<const StorageFile> files);
    // Read-only native Protocol 7 on a disposable virtual copy.
    StorageCatalog storage_catalog() const;
    std::vector<u8> export_storage(const std::string& guest_path) const;
    // One disposable native transaction, with all results returned only after verification.
    static constexpr std::size_t export_file_limit = 64;
    static constexpr std::size_t export_byte_limit = gii_sh4a.flash_bytes;
    std::vector<StorageFile> export_storage_batch(std::span<const std::string> guest_paths) const;

  private:
    std::unique_ptr<Machine> machine_;
    std::vector<u8> baseline_;
    std::string saved_flash_digest_;
};
} // namespace emu98
