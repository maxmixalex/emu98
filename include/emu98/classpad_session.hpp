#pragma once
#include "emu98/classpad_bw.hpp"

#include "emu98/storage.hpp"
#include <memory>
#include <atomic>

namespace emu98::classpad_bw {
struct FlashEntry {
    std::string name;
    u32 size;
    bool folder;
    std::u16string display_name;
};
struct FlashCatalog {
    std::vector<FlashEntry> entries;
    u32 free_bytes = 0;
};
// Validated SH7305 ClassPad updater region, optionally followed by persistent flash.
class ClassPadSession {
  public:
    static constexpr std::string_view profile = "classpad-330-plus";
    static constexpr std::size_t region_bytes = 0xd60000, flash_bytes = 0x2000000;
    static constexpr unsigned panel_height = 270;
    static constexpr std::size_t color_bytes = 0x1500000, color_flash_bytes = 0x4000000;
    static std::string_view os_version(std::span<const u8> bytes);
    bool color() const {
        return color_model(board_->info().model);
    }
    unsigned width() const {
        return color() ? ColorPanel::width : lcd_width;
    }
    unsigned height() const {
        return color() ? ColorPanel::height : lcd_height;
    }
    unsigned touch_height() const {
        return color() ? ColorPanel::touch_height : panel_height;
    }
    static bool image_size(u64 bytes) {
        return bytes == region_bytes || bytes == color_bytes || bytes == flash_bytes ||
               bytes == color_flash_bytes;
    }
    static bool recognizes(std::span<const u8> image);
    explicit ClassPadSession(std::vector<u8> image, std::string_view model = {});
    const Probe& board() const {
        return *board_;
    }
    const std::string& baseline_digest() const {
        return digest_;
    }
    std::string status_json() const;
    void run(u64 cycles);
    void step();
    void cold_restart();
    void pen(unsigned x, unsigned y, bool move = false);
    void release();
    static std::vector<std::string_view> key_names(bool color);
    void key(std::string_view name, std::string_view action);
    void release_all();
    void usb_connect(bool attached);
    u32 usb_enumerate();
    std::vector<u8> usb_read(u32 sector);
    void usb_write(u32 sector, std::string_view hex);
    void usb_eject();
    ClassPadSession fork() const;
    FlashCatalog storage_list(std::string_view directory = {},
                              const std::atomic_bool* stop = nullptr);
    std::vector<u8> storage_export(std::string_view path, const std::atomic_bool* stop = nullptr);
    FlashCatalog storage_import(std::span<const StorageFile> files, std::string_view directory = {},
                                const std::atomic_bool* stop = nullptr);
    void tap(unsigned x, unsigned y);
    std::set<u32> breakpoints;
    std::vector<u8> snapshot() const;
    void restore(std::span<const u8> bytes);

  private:
    std::set<unsigned> held_;
    ClassPadSession() = default;
    bool transferring_ = false;
    template <typename F> auto transfer(const std::atomic_bool* stop, F operation);
    u32 sectors_ = 0;
    std::vector<u8> usb_command(char op, u32 sector, std::string_view hex = {});
    void matrix(unsigned index, bool down);
    std::vector<u8> initial_;
    std::string digest_;
    std::unique_ptr<Probe> board_;
    struct Input {
        u64 cycle;
        char type;
        unsigned x, y;
        std::string payload{};
    };
    std::vector<Input> events_;
    void execute(u64 cycles, const std::set<u32>& stops);
};
} // namespace emu98::classpad_bw
