# 1. Your first script

Open a ROM, enter RUN or RUN-MAT and return to the ordinary arithmetic input line. Save any pending expression before continuing. This example clears the line.

## Create a file

Create a script in **Manage Lua scripts** and open it in the program editor. Save the following as a UTF-8 file named `sum.lua`. Choose the current session for this first run so that you can watch the calculator in the main window.

```lua
tap "AC/ON"
tap "2"
tap "+"
tap "3"
tap "EXE"
```

Expect 5 on the display. Each line presses and releases a key, in order [[key:AC/ON]], [[key:2]], [[key:+]], [[key:3]] and [[key:EXE]]. Lua allows the parentheses to be omitted for a single literal string argument. The last line could equally be written `tap("EXE")`.

## Watch execution

Leave the expression on screen for an extra second before evaluating it. Replace the file contents with the following program and run it again.

```lua
local before = emu.cycles
tap "AC/ON"
for _, key in ipairs({"2", "+", "3"}) do
    tap(key)
end
wait "1s"
tap "EXE"
print(emu.cycles - before)
```

`ipairs` supplies an index and a key name on each iteration. Only the second value is used. The variable `key` requires parentheses at the call site. `print` writes to the Lua script window. The count includes cycles spent pressing keys as well as waiting.
