-- Diagnostic mode

if calc.isOn then
    tap "SHIFT"
    wait "600ms"
    tap "AC/ON"
    wait "2.45s"
end

hold({"OPTN", "EXP", "AC/ON"}, "1.3s")
wait "900ms"
tap "F1"
