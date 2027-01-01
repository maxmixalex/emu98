-- OS ERROR mode (SH3)

emu.restart()
hold({"F2", "4", "AC/ON"}, "3.5s")
wait "400ms"
tap "9"
wait "800ms"
tap "*"
