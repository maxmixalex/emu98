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
    // A detached operating-system mount is never an alias of the card.
    // Recheck media identity before applying a validated sector delta.
    bool apply_sd_mount(const std::filesystem::path& path, u64 generation,
                        const std::string& digest);
    bool apply_sd_mount(const std::filesystem::path& path, u64 generation,
                        const std::string& digest, const SdSectorChanges& mount_labels);
    void edit_sd(std::span<const SdEditRequest> requests,
                 const std::function<bool()>& cancelled = {},
                 const std::function<void(std::size_t)>& staged = {});

    // Snapshots require the same original flash baseline and supported profile.
    // Restore is transactional; fork creates an independent running-state copy.
    std::vector<u8> save_snapshot() const;
    void validate_snapshot(std::span<const u8> bytes) const;
    void load_snapshot(std::span<const u8> bytes);
    Session fork() const;
    // Start the named program through the original firmware on an isolated
    // machine. Only adopt a run verified at the requested interpreter entry.
    // Without a breakpoint the guest stops at its first source statement.
    void launch_program(std::string_view name, std::optional<std::string_view> python_source,
                        std::span<const u32> break_lines = {},
                        const SourceConditions& conditions = {});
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
    void import_storage(std::span<const StorageFile> files, std::string_view directory,
                        const std::function<void(std::size_t)>& progress,
                        std::span<const std::string> replace_existing,
                        const std::function<bool()>& cancelled);
    // Read the live RAM directory. On GII also ask the OS on an isolated
    // copy for the SETUP descriptor of the current firmware.
    std::vector<StorageFile> main_memory_files() const;
    // Read RAM and the cached SETUP location only, never run guest code.
    std::vector<StorageFile> current_main_records() const {
        return main_records(true, false);
    }
    // Transfer validated G1M/G2M archives, including mixed groups, to live main memory.
    // Progress counts selected records, including records packed into one archive.
    void import_main_programs(std::span<const StorageFile> files,
                              const std::function<void(std::size_t)>& progress = {},
                              ProgramConflict conflict = ProgramConflict::reject);
    void import_main_programs(std::span<const StorageFile> files,
                              const std::function<void(std::size_t)>& progress,
                              ProgramConflict conflict, const std::function<bool()>& cancelled) {
        edit_main_programs(files, false, conflict, progress, cancelled);
    }
    // Rename and optional source changes commit in one verified transfer.
    void rename_main_program(const StorageFile& original, const StorageFile& replacement) {
        edit_main_programs(std::span(&replacement, 1), false, ProgramConflict::reject, {}, {},
                           &original);
    }
    void delete_main_programs(std::span<const StorageFile> confirmed,
                              const std::function<bool()>& cancelled = {});
    // Paste validated main memory archives, including fixed slots.
    void restore_main_records(std::span<const StorageFile> files, ProgramConflict conflict,
                              const std::function<bool()>& cancelled = {});
    // Native, isolated storage edit. All requested paths must succeed and the
    // expected catalog must match the staged medium before committing the fork.
    StorageCatalog edit_storage(StorageEdit edit, std::span<const std::string> paths,
                                const std::function<bool()>& cancelled = {},
                                const std::function<void(StorageEditStage)>& observe = {});
    // Stage all source bytes before writing one volume, including folder trees.
    // Conflict policies apply only to main memory records.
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
    // A complete GII flash image bounds every supported internal storage
    // volume, including the 3,112,960-byte GIII volume. SD uses its own capacity.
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
    std::optional<std::vector<StorageFile>> direct_msc_records() const;
    std::vector<StorageFile> main_records(bool include_usb_setup, bool probe = true) const;
    std::vector<StorageFile> export_msc_files(std::span<const std::string> paths,
                                              const std::function<bool()>& cancelled) const;
    std::unique_ptr<Machine> apply_msc_archives(std::span<const SdEditRequest> edits,
                                                const std::function<bool()>& cancelled);
    void restore_msc_records(std::span<const StorageFile> files,
                             const std::function<bool()>& cancelled);
    struct GiiiCopySource {
        std::vector<std::u16string> path;
        u32 size;
    };
    StorageCatalog transact_giii_usb_storage(
        std::span<const SdEditRequest> requests, std::span<const GiiiCopySource> sources,
        const std::function<bool()>& cancelled,
        const std::function<void(StorageEditStage)>& observe = {},
        const std::function<std::vector<u8>(std::span<const u8>)>& editor = {});
    void edit_main_programs(std::span<const StorageFile> files, bool deleting,
                            ProgramConflict conflict,
                            const std::function<void(std::size_t)>& progress,
                            const std::function<bool()>& cancelled,
                            const StorageFile* original = nullptr);
    void import_storage_files(std::span<const StorageFile> files, std::string_view directory,
                              const std::function<void(std::size_t)>& progress,
                              const std::function<bool()>& cancelled = {},
                              std::span<const std::string> replace_existing = {});
    std::unique_ptr<Machine> storage_write_fork(bool main_only = false) const;
    void adopt_machine(std::unique_ptr<Machine> next);
    std::unique_ptr<Machine> machine_;
    u64 media_generation_ = 0;
    struct SetupLocation {
        u64 generation, writes;
        u32 address;
    };
    mutable std::optional<SetupLocation> setup_location_;
    std::vector<u8> baseline_;
    std::string saved_flash_digest_;
};
} // namespace emu98
