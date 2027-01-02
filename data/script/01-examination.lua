-- Examination mode

local ms, s = duration.ms, duration.s

if calc.isOn then
    tap "SHIFT"
    wait(ms(600))
    tap "AC/ON"
    wait(s(2.45))
end

hold({"COS", "7", "AC/ON"}, s(1.3))
