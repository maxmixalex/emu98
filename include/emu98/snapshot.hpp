#pragma once
#include "emu98/machine.hpp"

namespace emu98 {
// E98STATE v2 (reads v1): portable, bounded, little-endian snapshot of the experimental
// SH7305 model. No host paths, native struct dumps, or original flash image.
// USB and SD controller attachment is explicitly unsupported in this version.
class SnapshotCodec {
  public:
    static constexpr std::size_t max_bytes = 16 * 1024 * 1024;
    static std::vector<u8> save(const Machine& machine, std::span<const u8> baseline);
    static std::unique_ptr<Machine> load(std::span<const u8> bytes, std::span<const u8> baseline);

  private:
    template <class Archive, class Model> static void transfer(Archive& a, Model& m);
    template <class Archive, class Profile> static void transfer_profile(Archive& a, Profile& p);
    template <class Archive, class Nor> static void transfer_nor(Archive& a, Nor& nor);
    static void validate(const Machine& m);
};
} // namespace emu98
