-- OS ERROR mode (SH3)

if not emu.isolated and not confirm("Keep virtual flash, discard volatile RAM, and restart?") then return end

local ms, s = duration.ms, duration.s

emu.restart()
hold({"F2", "4", "AC/ON"}, s(3.5))
wait(ms(400))
tap "9"
wait(ms(800))
tap "*"
