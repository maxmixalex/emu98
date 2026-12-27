#pragma once
#include "emu98/machine.hpp"
#include "emu98/snapshot.hpp"
#include "emu98/sd_catalog.hpp"
#include <functional>
#include <variant>

namespace emu98 {
struct StorageCatalog {
    std::vector<UsbEntry> entries;
    u32 free_bytes = 0;
    // Exact native optimizer delta, requested explicitly on a disposable copy.
    std::optional<u32> reclaimable_bytes;
    // Allocated extents belonging to deleted records in validated Bfile metadata.
    // This is not a promise about the actual gain of the native optimizer.
    std::optional<u32> obsolete_bytes = std::nullopt;
    // Actual allocatable capacity when exposed by a native FAT volume.
    std::optional<u32> capacity_bytes = std::nullopt;
};
enum class StorageEdit : u8 {
    create_directory,
    delete_empty_directory,
    delete_files,
    rename_file,
    rename_directory,
    optimize
};
enum class StorageEditStage : u8 { preparing, editing, verifying };
enum class ProgramConflict : u8 { reject, skip, replace };
struct G1mProgram {
    std::string name; // UTF-8, including the calculator's distinct minus glyph.
    u32 size;
};
std::vector<G1mProgram> inspect_g1m_programs(std::span<const u8> data);
// UTF-8 BASIC name without an extension to the USB PROGRAM filename.
std::string projected_program_filename(std::string_view utf8_name);
struct MainMemoryPath {
    // Source: category and archive filename. Destination: PROGRAM and
    // optional new BASIC name (empty preserves all names in an archive).
    std::string category, name;
    auto operator<=>(const MainMemoryPath&) const = default;
};
MainMemoryPath main_memory_path(const StorageFile& file);
// A native Bfile catalog path, exact UTF-16 FAT path, or main memory entry.
using StoragePath = std::variant<std::string, std::vector<std::u16string>, MainMemoryPath>;
struct StorageCopyRequest {
    StoragePath source, destination;
    u32 size;
    // A folder is an explicit marker, followed by individual child requests.
    // Merging skips the existing marker; unrelated children stay untouched.
    bool directory = false;
    std::optional<u32> replace_size = std::nullopt;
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
    void configure_sd(std::span<const u8> image, bool writable = true);
    void configure_sparse_sd(SparseSdImage image, bool writable = true);
    void configure_file_sd(std::shared_ptr<FileSdImage> image);

    // Simulate card removal and insertion after committing host filesystem edits.
    void edit_sd(std::span<const SdEditRequest> requests,
                 const std::function<bool()>& cancelled = {},
                 const std::function<void(std::size_t)>& staged = {});

    // Snapshots require the same original flash baseline and supported profile.
    // Restore is transactional; fork creates an independent running-state copy.
    std::vector<u8> save_snapshot() const;
    void load_snapshot(std::span<const u8> bytes);
    Session fork() const;
    // Read the original OS USB disk on a disposable fork, including its @MainMem view.
    std::vector<u8>
    read_cg_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress = {}) const;
    // Start the named program through the original firmware on an isolated
    // machine. Only adopt a run verified at the requested interpreter entry.
    // Without a breakpoint the guest stops at its first source statement.
    void launch_program(std::string_view name, std::optional<std::string_view> python_source,
                        std::span<const u32> break_lines = {});
    // Continue an existing interpreter, or start the program explicitly
    // selected in its debugger. A null BASIC name selects the Python debugger.
    void run_selected_program(std::optional<std::string_view> basic_name, BasicStep step);
    void stop_program(bool python);
    void exit_examination_mode();
    std::string baseline_digest() const;
    RomIdentity baseline_identity() const;
    // Read the original OS's USB logical disk on a disposable running-state fork.
    // The original session, original ROM and its virtual flash remain untouched.
    std::vector<u8>
    read_giii_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress = {}) const;
    // Unified staging interface for GIII, FD10 and CG100-family USB volumes.
    // The original CG10/20/50 storage editor uses the separate Bfile transport.
    std::vector<u8>
    read_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress = {}) const;
    StorageCatalog edit_usb_storage(std::span<const SdEditRequest> requests,
                                    const std::function<bool()>& cancelled = {});
    StorageCatalog
    edit_usb_volume(const std::function<std::vector<u8>(std::span<const u8>)>& editor,
                    const std::function<bool()>& cancelled = {});
    // Stage ordinary FAT storage edits, write via native USB, and publish only
    // after verifying the changed sectors and ejecting through the OS.
    StorageCatalog edit_giii_usb_storage(std::span<const SdEditRequest> requests,
                                         const std::function<bool()>& cancelled = {});

    // Suspend the owner session while an external editor works on a staged
    // logical disk. Reconcile file changes, never raw external disk metadata.
    // The callback must not reenter or mutate this Session.
    StorageCatalog
    edit_giii_usb_volume(const std::function<std::vector<u8>(std::span<const u8>)>& editor,
                         const std::function<bool()>& cancelled = {});

    // Native Protocol 7 (SH4A) or stock Bfile calls (SH3) on a running-state fork; validate on
    // the staged medium, then adopt the running fork. Only explicitly selected names
    // in the destination directory may be replaced.
    // Idle compatibility NOR and detached USB; validate the native protocol/ABI. Failure is atomic.
    void import_storage(std::span<const StorageFile> files, std::string_view directory = {},
                        const std::function<void(std::size_t)>& progress = {},
                        std::span<const std::string> replace_existing = {});
    // Read the live RAM directory. On GII also ask the OS on an isolated
    // copy for the SETUP descriptor of the current firmware.
    std::vector<StorageFile> main_memory_files() const;
    // Validate and transfer normal PROGRAM archives to live main memory.
    // Progress counts selected programs, including records packed into one archive.
    void import_main_programs(std::span<const StorageFile> files,
                              const std::function<void(std::size_t)>& progress = {},
                              ProgramConflict conflict = ProgramConflict::reject);
    void delete_main_programs(std::span<const StorageFile> confirmed,
                              const std::function<bool()>& cancelled = {});
    // Paste validated program archives or type FE records copied from this machine.
    void restore_main_records(std::span<const StorageFile> files, ProgramConflict conflict,
                              const std::function<bool()>& cancelled = {});
    // Native, isolated storage edit. All requested paths must succeed and the
    // expected catalog must match the staged medium before committing the fork.
    StorageCatalog edit_storage(StorageEdit edit, std::span<const std::string> paths,
                                const std::function<bool()>& cancelled = {},
                                const std::function<void(StorageEditStage)>& observe = {});
    // Stage all source bytes before writing one volume, including folder trees.
    // Conflict policies apply only to programs in main memory.
    static constexpr std::size_t copy_byte_limit = 64u * 1024 * 1024;
    void copy_storage_files(std::span<const StorageCopyRequest> requests,
                            const std::function<bool()>& cancelled = {},
                            ProgramConflict conflict = ProgramConflict::reject);
    // Read-only native storage access on a disposable virtual copy.
    StorageCatalog storage_catalog(bool measure_reclaimable = false) const;
    u64 media_generation() const noexcept {
        return media_generation_;
    }
    std::vector<u8> export_storage(const std::string& guest_path) const;
    // One disposable native transaction, with all results returned only after verification.
    static constexpr std::size_t export_file_limit = 64;
    static constexpr std::size_t export_byte_limit = gii_sh4a.flash_bytes;
    std::vector<StorageFile>
    export_storage_batch(std::span<const std::string> guest_paths,
                         const std::function<bool()>& cancelled = {}) const;

  private:
    // Isolate guest file I/O from an attached host-backed SD image.
    Session storage_fork() const;
    struct MscProjection;
    mutable std::shared_ptr<MscProjection> projection_;
    const FatReader& projected_storage() const;
    StorageCatalog read_msc_catalog() const;
    std::vector<StorageFile> export_msc_files(std::span<const std::string> paths,
                                              const std::function<bool()>& cancelled) const;
    void restore_msc_records(std::span<const StorageFile> files,
                             const std::function<bool()>& cancelled);
    struct MscCopySource {
        std::vector<std::u16string> path;
        u32 size;
    };
    StorageCatalog
    edit_cg_filesystem(std::span<const SdEditRequest> requests,
                       const std::function<bool()>& cancelled,
                       const std::function<void(StorageEditStage)>& observe = {},
                       std::span<const MscCopySource> sources = {},
                       const std::function<std::vector<u8>(std::span<const u8>)>& editor = {});
    StorageCatalog transact_giii_usb_storage(
        std::span<const SdEditRequest> requests, std::span<const MscCopySource> sources,
        const std::function<bool()>& cancelled,
        const std::function<void(StorageEditStage)>& observe = {},
        const std::function<std::vector<u8>(std::span<const u8>)>& editor = {});
    void edit_main_programs(std::span<const StorageFile> files, bool deleting,
                            ProgramConflict conflict,
                            const std::function<void(std::size_t)>& progress,
                            const std::function<bool()>& cancelled, bool restoring_records = false);
    void import_storage_files(std::span<const StorageFile> files, std::string_view directory,
                              const std::function<void(std::size_t)>& progress,
                              const std::function<bool()>& cancelled = {},
                              std::span<const std::string> replace_existing = {});
    std::unique_ptr<Machine> storage_write_fork(bool main_only = false) const;
    void adopt_machine(std::unique_ptr<Machine> next);
    std::unique_ptr<Machine> machine_;
    u64 media_generation_ = 0;
    std::vector<u8> baseline_;
    std::string saved_flash_digest_;
};
} // namespace emu98
