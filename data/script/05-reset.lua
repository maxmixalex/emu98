-- RESET ALL

if calc.isOn then
    tap "SHIFT"
    wait "600ms"
    tap "AC/ON"
    wait "2.45s"
end

hold({"1", "3", "AC/ON"}, "1.3s")
