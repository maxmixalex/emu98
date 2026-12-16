#include "emu98/classpad_bw.hpp"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <tuple>

using namespace emu98;
using namespace emu98::classpad_bw;
namespace {
u32 number(std::string_view text) {
    int base = 10;
    if (text.starts_with("0x") || text.starts_with("0X")) {
        base = 16;
        text.remove_prefix(2);
    }
    u32 value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value, base);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        throw Fault("invalid unsigned integer");
    return value;
}
std::vector<u8> load(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    const auto size = stream.tellg();
    if (size <= 0 || size > 64 * 1024 * 1024)
        throw Fault("cannot open ROM or image exceeds 64 MiB");
    std::vector<u8> data(static_cast<std::size_t>(size));
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size())))
        throw Fault("failed to read ROM");
    return data;
}
void save_ppm(const std::filesystem::path& path, const ColorPanel& panel) {
    if (std::filesystem::symlink_status(path).type() != std::filesystem::file_type::not_found)
        throw Fault("Refusing to overwrite RGB output");
    auto pixels = panel.rgb();
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << ColorPanel::width << " " << ColorPanel::height << "\n255\n";
    out.write(reinterpret_cast<const char*>(pixels.data()), std::streamsize(pixels.size()));
    if (!out)
        throw Fault("Failed to write RGB output");
}
void save_pbm(const std::filesystem::path& path, const Frame& frame) {
    if (std::filesystem::symlink_status(path).type() != std::filesystem::file_type::not_found)
        throw Fault("refusing to overwrite an existing PBM output");
    std::ofstream out(path, std::ios::binary);
    out << "P4\n160 240\n";
    out.write(reinterpret_cast<const char*>(frame.bytes.data()),
              std::streamsize(frame.bytes.size()));
    if (!out)
        throw Fault("failed to write PBM");
}
std::string_view access_name(Access access) {
    switch (access) {
    case Access::fetch:
        return "fetch";
    case Access::read:
        return "read";
    case Access::write:
        return "write";
    }
    return "unknown";
}
std::string_view stop_name(Stop stop) {
    switch (stop) {
    case Stop::budget:
        return "budget";
    case Stop::sleep:
        return "sleep";
    case Stop::bus:
        return "bus";
    case Stop::cpu_fault:
        return "cpu-fault";
    }
    return "unknown";
}
void usage() {
    std::cout << "ClassPad BW research probe (not a supported calculator session)\n"
                 "  emu98-cp-bw-probe models\n"
                 "  emu98-cp-bw-probe run MODEL ROM ROM_BASE ENTRY RAM_BASE RAM_SIZE STEPS\n"
                 "  emu98-cp-bw-probe run-ram MODEL IMAGE LOAD ENTRY RAM_BASE RAM_SIZE STEPS\n"
                 "      [--offset BYTES] [--length BYTES] [--boot-rom PATH] [--boot-rom-base "
                 "ADDRESS] (run-ram only)\n"
                 "      [--nand-9873 RAW] [--sp ADDRESS] [--entry-sr VALUE] [--lcd ADDRESS --pbm "
                 "NEW_FILE] [--stride "
                 "BYTES] "
                 "[--panel-pbm NEW_FILE | --panel-ppm NEW_FILE]\n"
                 "      [--lsb-first] [--invert] [--sh7305-reset] [--sh7291-init] [--sh7724-pfc]\n"
                 "      [--gpio PORT:MASK:LEVELS] [--pll-seed VALUE] [--frq-seed VALUE] "
                 "[--pull-seed BYTE] [--rtc-hz HZ] [--sh7305-boot PCLK_HZ] [--nor-x16] "
                 "[--erased-to BYTES] [--nor-buffer] [--s29gl256p | --s29gl512p]\n"
                 "      [--follow-sleep] [--cp330-pen] [--contact CYCLE:X:Y:DOWN]\n"
                 "      [--pen-pin PORT:PIN:ACTIVE_LOW] [--pen X:Y]\n"
                 "      [--adc-level CHANNEL:VALUE] [--adc-pen CHANNEL:X_OR_Y:REVERSE:RELEASED] "
                 "(diagnostics only)\n"
                 "Addresses and sizes must be supplied from evidence. Decimal or 0x hex.\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc == 1 || std::string_view(argv[1]) == "--help") {
            usage();
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "models") {
            for (const auto& m : models())
                std::cout << m.id << '\t' << m.name << '\t' << m.soc_candidate
                          << " (unverified SoC candidate)\t160x240\tpen\n";
            return 0;
        }
        const bool ram_entry = std::string_view(argv[1]) == "run-ram";
        if (argc < 9 || (!ram_entry && std::string_view(argv[1]) != "run")) {
            usage();
            return 2;
        }
        const auto& info = model_info(argv[2]);
        Map map{ram_entry ? 0u : number(argv[4]),
                number(argv[5]),
                number(argv[6]),
                number(argv[7]),
                {},
                false,
                {}};
        if (ram_entry)
            map.ram_load = number(argv[4]);
        const auto steps = number(argv[8]);

        std::optional<u32> lcd;
        std::filesystem::path pbm, panel, ppm;
        unsigned stride = lcd_stride;
        std::optional<u32> erased_to;
        bool nor_buffer = false;
        u32 offset = 0;
        std::optional<u32> length;
        bool lsb = false, invert = false;
        std::vector<std::tuple<char, u8, u8>> pins;
        std::optional<std::tuple<char, unsigned, bool>> pen_pin;
        std::optional<std::pair<u16, u16>> pen;
        std::vector<std::tuple<u32, u16, u16, bool>> contacts;
        std::filesystem::path boot_rom, nand_path;
        std::optional<u32> boot_base;
        std::vector<std::pair<unsigned, u16>> adc_levels;
        std::vector<std::tuple<unsigned, bool, bool, u16>> adc_axes;
        for (int i = 9; i < argc; ++i) {
            const std::string_view option(argv[i]);
            if (option == "--sh7305-reset")
                map.sh7305_reset = true;
            else if (option == "--follow-sleep")
                map.follow_sleep = true;
            else if (option == "--cp330-pen")
                map.paired_pen = true;
            else if (option == "--s29gl256p" || option == "--s29gl512p") {
                if (map.gl_series())
                    throw Fault("Choose one NOR geometry");
                map.s29gl256p = option == "--s29gl256p";
                map.s29gl512p = !map.s29gl256p;
                map.nor_x16 = true;
                nor_buffer = true;
            } else if (option == "--nor-buffer")
                nor_buffer = true;
            else if (option == "--nor-x16")
                map.nor_x16 = true;
            else if (option == "--sh7724-pfc")
                map.sh7724_pfc = true;
            else if (option == "--sh7291-init")
                map.sh7291_init = true;
            else if (option == "--lsb-first")
                lsb = true;
            else if (option == "--invert")
                invert = true;
            else if (option == "--nand-9873" || option == "--entry-sr" || option == "--sp" ||
                     option == "--lcd" || option == "--pbm" || option == "--stride" ||
                     option == "--gpio" || option == "--pll-seed" || option == "--frq-seed" ||
                     option == "--pull-seed" || option == "--rtc-hz" || option == "--panel-ppm" ||
                     option == "--panel-pbm" || option == "--erased-to" ||
                     option == "--sh7305-boot" || option == "--pen-pin" || option == "--pen" ||
                     option == "--contact" || option == "--adc-level" || option == "--adc-pen" ||
                     (ram_entry && (option == "--boot-rom" || option == "--boot-rom-base")) ||
                     (ram_entry && (option == "--offset" || option == "--length"))) {
                if (++i == argc)
                    throw Fault("missing option value");
                if (option == "--panel-ppm")
                    ppm = argv[i];
                else if (option == "--panel-pbm")
                    panel = argv[i];
                else if (option == "--erased-to")
                    erased_to = number(argv[i]);
                else if (option == "--nand-9873")
                    nand_path = argv[i];
                else if (option == "--boot-rom")
                    boot_rom = argv[i];
                else if (option == "--boot-rom-base")
                    boot_base = number(argv[i]);
                else if (option == "--contact" || option == "--adc-level" ||
                         option == "--adc-pen") {
                    std::string_view rest(argv[i]);
                    std::vector<std::string_view> fields;
                    while (true) {
                        const auto colon = rest.find(':');
                        fields.push_back(rest.substr(0, colon));
                        if (colon == std::string_view::npos)
                            break;
                        rest.remove_prefix(colon + 1);
                    }
                    if (option == "--contact") {
                        if (fields.size() != 4)
                            throw Fault("expected CYCLE:X:Y:DOWN");
                        const auto cycle = number(fields[0]), x = number(fields[1]),
                                   y = number(fields[2]), down = number(fields[3]);
                        if (x > 65535 || y > 65535 || down > 1 || cycle >= steps ||
                            (!contacts.empty() && std::get<0>(contacts.back()) >= cycle))
                            throw Fault("invalid or unordered pen contact");
                        contacts.emplace_back(cycle, u16(x), u16(y), bool(down));
                        continue;
                    }
                    const bool axis = option == "--adc-pen";
                    if (fields.size() != (axis ? 4u : 2u))
                        throw Fault("invalid ADC binding");
                    const auto channel = number(fields[0]);
                    if (channel > 3)
                        throw Fault("ADC channel outside 0..3");
                    if (axis) {
                        const auto reverse = number(fields[2]), released = number(fields[3]);
                        if ((fields[1] != "X" && fields[1] != "Y") || reverse > 1 ||
                            released > 1023)
                            throw Fault("invalid ADC axis, polarity or released level");
                        adc_axes.emplace_back(channel, fields[1] == "Y", bool(reverse),
                                              u16(released));
                    } else {
                        const auto level = number(fields[1]);
                        if (level > 1023)
                            throw Fault("ADC level outside 0..1023");
                        adc_levels.emplace_back(channel, u16(level));
                    }
                } else if (option == "--pll-seed")
                    map.pll_seed = number(argv[i]);
                else if (option == "--frq-seed")
                    map.frq_seed = number(argv[i]);
                else if (option == "--pull-seed") {
                    const auto value = number(argv[i]);
                    if (value > 255)
                        throw Fault("pull seed must fit a byte");
                    map.pull_seed = u8(value);
                } else if (option == "--sh7305-boot")
                    map.pclk_hz = number(argv[i]);
                else if (option == "--rtc-hz")
                    map.rtc_hz = number(argv[i]);
                else if (option == "--pen") {
                    const std::string_view arg(argv[i]);
                    const auto colon = arg.find(':');
                    if (colon == std::string_view::npos)
                        throw Fault("expected normalized X:Y");
                    const auto x = number(arg.substr(0, colon)), y = number(arg.substr(colon + 1));
                    if (x > 65535 || y > 65535)
                        throw Fault("pen coordinates must fit 16 bits");
                    pen = {u16(x), u16(y)};
                } else if (option == "--pen-pin") {
                    const std::string_view arg(argv[i]);
                    const auto colon = arg.find(':', 2);
                    if (arg.size() < 5 || arg[1] != ':' || colon == std::string_view::npos)
                        throw Fault("expected PORT:PIN:ACTIVE_LOW");
                    const auto pin = number(arg.substr(2, colon - 2));
                    const auto active_low = number(arg.substr(colon + 1));
                    if (pin >= 8 || active_low > 1)
                        throw Fault("invalid pen pin or polarity");
                    pen_pin = {arg[0], pin, bool(active_low)};
                } else if (option == "--gpio") {
                    const std::string_view arg(argv[i]);
                    const auto colon = arg.find(':', 2);
                    if (arg.size() < 5 || arg[1] != ':' || colon == std::string_view::npos)
                        throw Fault("expected PORT:MASK:LEVELS");
                    const auto mask = number(arg.substr(2, colon - 2));
                    const auto levels = number(arg.substr(colon + 1));
                    if (mask > 255 || levels > 255)
                        throw Fault("GPIO mask and levels must fit a byte");
                    pins.emplace_back(arg[0], u8(mask), u8(levels));
                } else if (option == "--entry-sr")
                    map.entry_sr = number(argv[i]);
                else if (option == "--sp")
                    map.stack = number(argv[i]);
                else if (option == "--lcd")
                    lcd = number(argv[i]);
                else if (option == "--pbm")
                    pbm = argv[i];
                else if (option == "--offset")
                    offset = number(argv[i]);
                else if (option == "--length")
                    length = number(argv[i]);
                else
                    stride = number(argv[i]);
            } else
                throw Fault("unknown option");
        }
        const auto limit = map.gl_series() ? 1'000'000'000u : 100'000'000u;
        if (steps > limit)
            throw Fault("step budget exceeds " + std::to_string(limit));
        if (lcd.has_value() != !pbm.empty())
            throw Fault("--lcd and --pbm must be supplied together");
        auto rom = load(argv[3]);
        if (nor_buffer && !erased_to)
            throw Fault("--nor-buffer requires --erased-to");
        if (erased_to) {
            if (!map.nor_x16 || ram_entry || *erased_to <= rom.size() ||
                *erased_to > 64 * 1024 * 1024)
                throw Fault("erased extension requires x16 ROM and a larger size up to 64 MiB");
            std::cout << "experimental erased tail from=" << rom.size() << " to=" << *erased_to
                      << '\n';
            if (nor_buffer)
                map.nor_buffer_start = u32(rom.size());
            rom.resize(*erased_to, 0xff);
        }
        if (offset > rom.size() || (length && *length > rom.size() - offset))
            throw Fault("initial RAM image slice is outside the input file");
        const auto image =
            std::span<const u8>(rom).subspan(offset, length ? *length : rom.size() - offset);
        if ((!ppm.empty() && !color_model(info.model)) ||
            (!panel.empty() && color_model(info.model)))
            throw Fault("Use --panel-ppm for color and --panel-pbm for monochrome");
        Probe probe(info.model, image, map);
        if (!nand_path.empty())
            probe.attach_nand_9873(load(nand_path));
        if (!boot_rom.empty()) {
            const auto bytes = load(boot_rom);
            probe.attach_boot_rom(boot_base.value_or(0), bytes);
        } else if (boot_base)
            throw Fault("--boot-rom-base requires --boot-rom");
        for (const auto& [channel, level] : adc_levels)
            probe.adc_input(channel, level);
        for (const auto& [channel, y_axis, reverse, released] : adc_axes)
            probe.connect_pen_axis(channel, y_axis, reverse, released);
        for (const auto& [port, mask, levels] : pins)
            probe.gpio_inputs(port, mask, levels);
        if (pen_pin) {
            const auto& [port, pin, active_low] = *pen_pin;
            probe.connect_pen_detect(port, pin, active_low);
        }
        if (map.paired_pen && (pen_pin || !adc_axes.empty()))
            throw Fault("conflicting pen wiring");
        if ((pen || !contacts.empty()) && !pen_pin && adc_axes.empty() && !map.paired_pen)
            throw Fault("pen requires explicit diagnostic wiring");
        if (pen) {
            probe.digitizer().contact(pen->first, pen->second, true);
        }
        auto replay = [&]() {
            for (const auto& [cycle, x, y, down] : contacts) {
                if (cycle > probe.cpu().cycles) {
                    auto interim = probe.run(cycle - probe.cpu().cycles);
                    if (interim.stop == Stop::bus || interim.stop == Stop::cpu_fault ||
                        probe.cpu().cycles != cycle)
                        return interim;
                }
                probe.digitizer().contact(x, y, down);
            }
            return probe.run(steps - probe.cpu().cycles);
        };
        const auto result = replay();
        std::cout << "model=" << info.id << " mode=" << (ram_entry ? "ram-entry" : "rom-entry")
                  << " stop=" << stop_name(result.stop) << " executed=" << probe.cpu().cycles
                  << " instruction_pc=0x" << std::hex << result.instruction_pc << " pc=0x"
                  << probe.cpu().pc;
        std::cout << " exceptions=" << std::dec << probe.cpu().exceptions
                  << " illegal=" << probe.cpu().illegal << " interrupts=" << probe.cpu().interrupts
                  << " nor_idle_writes=" << probe.nor_idle_writes()
                  << " nor_erases=" << probe.nor_erases()
                  << " nor_programs=" << probe.nor_programs()
                  << " panel_writes=" << probe.panel_writes() << std::hex;
        if (result.bus)
            std::cout << " access=" << access_name(result.bus->access) << " address=0x"
                      << result.bus->address << " width=" << std::dec << result.bus->width;
        if (result.bus && result.bus->value)
            std::cout << " value=0x" << std::hex << *result.bus->value;
        if (!result.detail.empty())
            std::cout << " reason=" << result.detail;
        if (result.stop == Stop::bus || result.stop == Stop::cpu_fault)
            std::cout << " pr=0x" << std::hex << probe.cpu().pr << " r0=0x" << probe.cpu().r[0]
                      << " r1=0x" << probe.cpu().r[1] << " r4=0x" << probe.cpu().r[4] << " sr=0x"
                      << probe.cpu().sr;
        std::cout << '\n';
        if (!ppm.empty())
            save_ppm(ppm, probe.color_panel());
        if (!panel.empty())
            save_pbm(panel, probe.panel_frame());
        if (lcd)
            save_pbm(pbm, probe.capture(*lcd, stride, lsb, invert));
        return result.stop == Stop::bus || result.stop == Stop::cpu_fault ? 3 : 0;
    } catch (const std::exception& error) {
        std::cerr << "ClassPad probe: " << error.what() << '\n';
        return 2;
    }
}
