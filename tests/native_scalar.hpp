#pragma once
#include "emu98/session.hpp"
#include <iostream>

inline void verify_native_scalars(const emu98::Session& source) {
    using namespace emu98;
    auto copy = source.fork();
    auto& m = copy.machine();
    const auto tap = [&](std::string_view key) {
        m.key(key);
        m.run(m.profile.model_ips / 3);
    };
    // The caller supplies a stock RUN-MAT session. Work only on this fork.
    for (const char* key : {"1", "2",   "3",   "4", "5", "6",     "7", "8",     "9", "STORE",
                            "A", "EXE", "NEG", "1", ".", "2",     "3", "STORE", "B", "EXE",
                            "0", ".",   "0",   "0", "1", "STORE", "C", "EXE",   "0", "STORE",
                            "D", "EXE", "1",   "2", "3", "4",     "5", "6",     "7", "8",
                            "9", "0",   "1",   "2", "3", "4",     "5", "STORE", "Z", "EXE"})
        tap(key);
    const auto scalars = inspect_basic_scalars(m);
    if (scalars.size() != 26 || scalars[0].value != "123456789" || scalars[1].value != "-1.23" ||
        scalars[2].value != "0.001" || scalars[3].value != "0" ||
        scalars[25].value != "123456789012345")
        throw Fault("Native BASIC scalar decoding disagrees with original assignments");
    // Inspecting variables must not modify even the fork's guest state.
    const auto before = copy.save_snapshot();
    (void)inspect_basic_scalars(m);
    if (copy.save_snapshot() != before)
        throw Fault("Native variable inspection changed guest state");
    edit_basic_scalar(m, 'A', "-2.5");
    // Evaluate the edited native record with the actual OS, not our decoder.
    for (const char* key : {"A", "+", "1", "STORE", "B", "EXE"})
        tap(key);
    const auto result = inspect_basic_scalars(m);
    if (result.size() != 26 || result[0].value != "-2.5" || result[1].value != "-1.5" ||
        result[25].value != "123456789012345")
        throw Fault("Native arithmetic disagrees with debugger scalar edit");
    std::cout << "PASS original BASIC A/B/C/D/Z exact decimal decoding and native arithmetic after "
                 "edit\n";
}
