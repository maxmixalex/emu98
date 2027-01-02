-- Self-test mode

-- Factory self-test may erase calculator data.
if calc.rom.series == "G" then return end

if not emu.isolated and not confirm("This script may erase calculator data. Continue?") then return end

local ms, s = duration.ms, duration.s

if calc.isOn then
    tap "SHIFT"
    wait(ms(600))
    tap "AC/ON"
    wait(s(2.45))
end

hold({"OPTN", "EXP", "AC/ON"}, s(1.3))
wait(ms(900))

if calc.rom.series == "GIII" then
    tap "F1"
else
    tap "5"
end

wait(ms(800))
tap "9"
wait(ms(800))
if calc.rom.series ~= "GIII" then
    tap "6"
    wait(ms(800))
end
tap "3"
