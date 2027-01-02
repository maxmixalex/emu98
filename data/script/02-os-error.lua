-- OS ERROR mode (SH4A)

if not emu.isolated and not confirm("Keep virtual flash, discard volatile RAM, and restart?") then return end

local s = duration.s

emu.restart()
hold({"OPTN", "EXP", "AC/ON"}, s(2.2))
