# Script files and the editor

## File formats

Emu98 reads UTF-8 `.lua` source files. User scripts live in `data/script` in the data directory. Built-in scripts can be run directly. To change one, select it in the manager and use **Save as** to name a copy.

**Edit** opens the selected file in the program editor. Use the adjacent menu to select an external editor. Set its executable and arguments in preferences. After editing externally, save to disk before executing from the manager.

## Host function hints

Request completion after `calc.screen.` to see the screen interface. Hover over a function to inspect parameters and results. Emu98 supplies `calc` and `emu` at the start of each run. No import is required. Emu98 executes the Lua file on the host computer, so there is no transfer to the calculator.
