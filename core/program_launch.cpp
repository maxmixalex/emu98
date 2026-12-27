#include "emu98/session.hpp"
#include "emu98/program_font.hpp"
#include <algorithm>
#include <set>

namespace emu98 {
namespace {
// A key can finish before the application has initialized the next screen.
// Wait for the firmware's key wait loop or an interpreter stop, bounded even
// if the user started in an unrelated application or modal dialog.
bool settle(Machine& m) {
    for (unsigned i = 0; i < 160; ++i) {
        if (m.at_breakpoint() || (m.cpu.sleeping && !m.keypad_taps_pending() && !m.deep_standby()))
            return true;
        m.run(1'000'000);
    }
    return false;
}
bool press(Machine& m, std::string_view key) {
    m.key(key);
    m.run(1'000'000);
    return settle(m);
}
std::string key_name(std::string_view name, bool python) {
    std::string result(name);
    if (python)
        for (auto& c : result)
            if (c >= 'A' && c <= 'Z')
                c = char(c + 32);
    return result;
}
// The standard file readers use one inverted six-pixel cell per character
// and a size separator. Read that selection with this ROM's own glyphs, so
// browsing past broken or password-protected programs need not execute them.
// Unknown glyphs are never taken as evidence of a match.
std::optional<std::string> selection(const Machine& menu, const ProgramFont& font) {
    if (!font.available())
        return {};
    const auto& lcd = menu.visible_lcd();
    for (unsigned row = 1; row <= 6; ++row) {
        const auto cell = [&](unsigned column) {
            std::vector<u8> pixels(6);
            for (unsigned i = 0; i < 6; ++i) {
                const auto x = column * 6 + i;
                for (unsigned y = 0; y < 8; ++y)
                    if (!(lcd[(8 * row + y) * 16 + x / 8] & (0x80u >> (x % 8))))
                        pixels[i] |= u8(1u << y);
            }
            return pixels;
        };
        if (cell(13) != font.columns(':'))
            continue;
        std::string result;
        for (unsigned col = 1; col <= 12; ++col) {
            const auto pixels = cell(col);
            unsigned c = 32;
            while (c < 127 && font.columns(u16(c)) != pixels)
                ++c;
            if (c == 127)
                return {};
            result.push_back(char(c));
        }
        while (!result.empty() && result.back() == ' ')
            result.pop_back();
        return result;
    }
    return {};
}
} // namespace

void Session::launch_program(std::string_view name, std::optional<std::string_view> python_source,
                             std::span<const u32> break_lines) {
    const bool python = python_source.has_value();
    auto& original = machine();
    if (original.serial_attached() || original.examination_mode() || !original.freezes_.empty() ||
        (original.usb() && original.usb()->attached()) || (original.sd() && original.sd()->busy()))
        throw Fault("Pause at an idle screen and disconnect devices before a native file transfer");
    if (python && !original.supports_python())
        throw Fault("This ROM has no recognized MicroPython interpreter.");
    if (python && original.profile.color_lcd && name.find_first_of("/\\") != name.npos)
        throw Fault("Select a Python script.");
    const bool modern = is_cg100_family(original.profile.id);
    const auto wanted = key_name(name, python);
    // The six-pixel glyph reader is for monochrome LCDs. On CG, verify
    // the selected name at the first interpreter stop on the private copy.
    const auto font =
        original.profile.color_lcd ? ProgramFont{} : ProgramFont(original.flash_image());
    bool found = false;
    std::vector<u32> offsets;
    if (!python) {
        for (const auto& p : original.debug_basic_programs()) {
            if (p.name == name) {
                found = true;
                for (auto line : break_lines) {
                    const auto entry = std::ranges::find_if(p.statements, [line](const auto& st) {
                        return st.breakable && st.line == line;
                    });
                    if (entry == p.statements.end())
                        throw Fault("Choose an executable BASIC line.");
                    offsets.push_back(entry->offset);
                }
            }
        }
        if (!found)
            throw Fault("Storage copy source changed; refresh storage");
    }
    auto clone = [&](const Machine& m) {
        auto copy =
            SnapshotCodec::load_with_card(SnapshotCodec::save(m, baseline_), baseline_, m.sd());
        if (copy->sd_ && copy->sd_->file_backed())
            copy->sd_->file_write_blocked_ = true;
        copy->clear_breakpoint();
        return copy;
    };
    // MENU toggles back into the last application when already on the home
    // screen. Try the post-transfer path first, then the home-screen shortcut.
    // All navigation, including probes of the remembered selection, happens
    // on private state without external links or writable host media.
    constexpr int exit_counts[]{1, -1, 2, 0};
    for (unsigned route = 0; route < std::size(exit_counts); ++route) {
        auto menu = clone(original);
        if (menu->deep_standby())
            press(*menu, modern ? "ON" : "AC/ON");
        if (!settle(*menu))
            continue;
        if (modern) {
            // HOME shortcuts follow the OS product descriptors, even when
            // a shared French image was opened with the CG100 keyboard.
            const auto product = cg_product_hint(menu->flash_image());
            const auto id = product.empty() ? menu->profile.id : product;
            const auto key = id == fx1au.id ? "E" : id == cg100.id ? "C" : "6";
            // Try the editor and a remembered shell tab, then the same
            // shortcuts when the user is already on HOME.
            if ((route < 2 && !press(*menu, "HOME")) || !press(*menu, key) ||
                (route % 2 && !press(*menu, "PREVTAB")) || !press(*menu, "TOOLS") ||
                !press(*menu, "2") || !press(*menu, "2"))
                continue;
        } else {
            const auto exit_count = exit_counts[route];
            for (int i = 0; i < exit_count; ++i)
                press(*menu, "EXIT");
            if ((exit_count >= 0 && !press(*menu, "MENU")) || !press(*menu, python ? "H" : "B"))
                continue;
        }
        std::set<std::string> seen;
        // Keep navigation finite even for unrecognized firmware.
        for (unsigned attempt = 0; attempt < 512; ++attempt) {
            const auto label = selection(*menu, font);
            if (label && !label->empty() && key_name(*label, python) != wanted &&
                name.size() <= 12 &&
                std::ranges::all_of(name, [](unsigned char c) { return c >= 32 && c < 127; })) {
                if (!seen.insert(*label).second || !press(*menu, "DOWN"))
                    break;
                continue;
            }
            auto trial = clone(*menu);
            // Stop before the first user statement. Never infer a match from
            // a highlighted row, sort order, language or a fixed RAM address.
            if (python) {
                trial->debug_python_enable(name, *python_source);
                trial->python_->attach = true;
                trial->debug_python_step(BasicStep::into);
            } else
                trial->debug_basic_step(BasicStep::into);
            if (modern) {
                if (!press(*trial, "OK") || !press(*trial, "TOOLS"))
                    break;
                press(*trial, "4"); // Run the selected file in the original Python app.
            } else
                press(*trial, "F1");
            std::string selected;
            u32 first_line = 0;
            if (trial->at_breakpoint()) {
                if (python) {
                    const auto& p = trial->python_->state;
                    if (p.stopped && !p.completed && !p.frames.empty()) {
                        selected = key_name(p.file, true);
                        first_line = p.line;
                    }
                } else if (const auto at = trial->basic_location()) {
                    selected = at->program;
                    first_line = at->line;
                }
            }
            if (first_line && selected == wanted) {
                const bool resume = !break_lines.empty() &&
                                    std::ranges::find(break_lines, first_line) == break_lines.end();
                if (python) {
                    trial->python_->attach = false;
                    trial->python_->state.file = name;
                    for (auto line : break_lines)
                        trial->debug_python_break(line);
                    if (resume)
                        trial->debug_python_step(BasicStep::resume);
                } else {
                    for (auto offset : offsets)
                        trial->debug_basic_break(name, offset);
                    if (resume)
                        trial->debug_basic_step(BasicStep::resume);
                }
                for (const auto addr : original.breakpoints())
                    trial->add_breakpoint(addr);
                if (trial->sd_)
                    trial->sd_->file_write_blocked_ = false;
                adopt_machine(std::move(trial));
                return;
            }
            // CG100 puts a blank module.py editor buffer before the first
            // stored script. It can finish without a user statement.
            if (selected.empty() && modern && !attempt && press(*menu, "DOWN"))
                continue;
            if (selected.empty() || !seen.insert(selected).second || !press(*menu, "DOWN"))
                break;
        }
    }
    throw Fault("The calculator could not start this program. Check its syntax and return to the "
                "main menu.");
}

void Session::run_selected_program(std::optional<std::string_view> basic_name, BasicStep step) {
    auto& current = machine();
    const bool can_start = step == BasicStep::resume || step == BasicStep::into;
    if (!basic_name) {
        const auto& p = current.python_;
        // Attach-to-next-script has no specific file. Never hijack an
        // in-progress call, an exception stop or a passive attach request.
        if (!can_start || !p || p->attach || p->state.completed || !p->calls.empty()) {
            current.debug_python_step(step);
            return;
        }
        auto points = p->state.breakpoints;
        launch_program(p->state.file, p->state.source);
        auto& state = machine().python_->state;
        state.breakpoints = std::move(points);
        if (step == BasicStep::resume && !std::ranges::binary_search(state.breakpoints, state.line))
            machine().debug_python_step(step);
        return;
    }
    if (!can_start || basic_name->empty() || !current.basic_binding_ || current.basic_execution_ ||
        current.basic_completion_ || current.basic_location()) {
        current.debug_basic_step(step);
        return;
    }
    // The BASIC panel supports multiple offsets per line and breakpoints in
    // subprograms. Preserve the exact digest-bound entries across navigation.
    auto points = current.basic_breakpoints_;
    launch_program(*basic_name, std::nullopt);
    auto& m = machine();
    m.basic_breakpoints_ = std::move(points);
    if (step == BasicStep::resume) {
        m.basic_step_ = BasicStep::resume;
        if (!m.basic_breakpoint_hit())
            m.debug_basic_step(step);
    }
}

void Session::stop_program(bool python) {
    auto& m = machine();
    const bool interrupt =
        python ? m.python_ && !m.python_->state.frames.empty() && !m.python_->state.completed
               : m.basic_execution_.has_value();
    if (python)
        m.debug_python_disable();
    else
        m.debug_basic_disable();
    if (interrupt) {
        if (is_cg100_family(m.profile.id)) {
            press(m, "AC");
            // Short scripts can finish before the OS polls AC, opening
            // the shell's Clear All confirmation. Dismiss it without edits.
            press(m, "BACK");
        } else {
            press(m, "AC/ON");
            if (!python)
                press(m, "EXIT");
        }
    } else
        settle(m);
}
} // namespace emu98
