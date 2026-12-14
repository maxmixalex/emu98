#pragma once
#include "emu98/machine.hpp"

namespace emu98 {
// E98STATE v1–v12 and CG v15: portable, bounded, little-endian snapshot of the experimental
// SH7305 model. No host paths, native struct dumps or original flash.
// V3 references immutable SD media by SHA-256. V5 embeds writable card data.
class SnapshotCodec {
  public:
    static constexpr std::size_t max_bytes = 144 * 1024 * 1024;
    static std::vector<u8> save(const Machine& machine, std::span<const u8> baseline);
    static std::unique_ptr<Machine> load(std::span<const u8> bytes, std::span<const u8> baseline,
                                         std::span<const u8> sd_image = {},
                                         const SparseSdImage* sparse_image = nullptr,
                                         const SdController* external_card = nullptr);
    static std::unique_ptr<Machine> load_with_card(std::span<const u8> bytes,
                                                   std::span<const u8> baseline,
                                                   const SdController* card);

  private:
    template <class Archive, class Model> static void transfer(Archive& a, Model& m);
    template <class Archive, class Profile> static void transfer_profile(Archive& a, Profile& p);
    template <class Archive, class Nor> static void transfer_nor(Archive& a, Nor& nor);
    template <class Archive, class Controller> static void transfer_usb(Archive& a, Controller& u);
    template <class Archive, class Controller>
    static void transfer_sd(Archive& a, Controller& s, bool wide = false);
    template <class Archive, class Controller>
    static void transfer_scif(Archive& a, Controller& s, u64 now);
    static void validate_devices(const Machine& m);
    static void validate(const Machine& m);
};
} // namespace emu98
