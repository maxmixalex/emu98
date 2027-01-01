-- Self-test mode

-- Factory self-test may erase calculator data.
if calc.rom.series == "G" then return end

if calc.isOn then
    tap "SHIFT"
    wait "600ms"
    tap "AC/ON"
    wait "2.45s"
end

hold({"OPTN", "EXP", "AC/ON"}, "1.3s")
wait "900ms"

if calc.rom.series == "GIII" then
    tap "F1"
else
    tap "5"
end

wait "800ms"
tap "9"
wait "800ms"
if calc.rom.series ~= "GIII" then
    tap "6"
    wait "800ms"
end
tap "3"
