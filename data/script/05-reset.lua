-- RESET ALL

if not emu.isolated and not confirm("This script may erase calculator data. Continue?") then return end

local ms, s = duration.ms, duration.s

if calc.isOn then
    tap "SHIFT"
    wait(ms(600))
    tap "AC/ON"
    wait(s(2.45))
end

hold({"1", "3", "AC/ON"}, s(1.3))
