#pragma once
#include "emu98/machine.hpp"

namespace emu98 {
// Frontend-neutral ownership and lifecycle. Access is serialized by the caller.
// Machine state and virtual flash never alias a host file.
class Session {
  public:
    Session() = default;
    explicit Session(std::unique_ptr<Machine> machine);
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

    // Stage and verify on a disposable copy, then cold boot the result.
    // Currently restricted to the validated Bfile ABI, compatibility NOR and
    // no attached virtual devices. Failure leaves the entire session intact.
    void import_storage(std::span<const StorageFile> files);

  private:
    std::unique_ptr<Machine> machine_;
    std::string saved_flash_digest_;
};
} // namespace emu98
