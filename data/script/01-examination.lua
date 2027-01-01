-- Examination mode

if calc.isOn then
    tap "SHIFT"
    wait "600ms"
    tap "AC/ON"
    wait "2.45s"
end

hold({"COS", "7", "AC/ON"}, "1.3s")
