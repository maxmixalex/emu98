# Debugger

[CASIO Python](python.en.md) » [Using the calculator and Emu98](python-using.en.md) » Debugger  |  [Previous](python-17-editor.en.md)  |  [Next](python-library.en.md)

## Start and control execution

In the [two-file example](python-10-modules.en.md), open main.py. Follow the definition of twice. Press F9 on its return line in arith.py. Return to the entry and press F5. Execution stops in the imported module with x equal to 21.

| Key | Action |
| --- | --- |
| F5 | Send the entry and its dependencies, then debug. Resume when paused. |
| F9 | Toggle a file and line breakpoint. Equal line numbers in other files are independent. |
| F10 | Step over calls in the current frame |
| F11 | Step into a function or module |
| Shift+F11 | Run until this frame returns |
| Shift+F5 | Interrupt and end the session |

With no breakpoints, the debugger pauses on the first executable statement. Blank lines and comments have no executable code.

## Inspect the call stack

Select a frame to inspect its file, line, parameters, locals and captured bindings. Selecting a caller changes the view while execution remains suspended. Variables in inactive frames are read-only.

Dependencies appear as read-only source snapshots during debugging. To change a module, end the session, save the original file, then restart from the entry script. Restart the calculator shell if it still retains earlier definitions.

## Tracing a failure across files

In the two-file example, change the return expression in `arith.py` to `return x / 0`. Set breakpoints on the call and return lines. At the call, F11 enters `arith.py`. The active frame shows `x` while the preceding frame shows the caller’s local names.

Restore the return expression and send the project again. Keep only the breakpoint on the call. F10 should execute the call and continue in its caller. If execution stops inside the module, check for another breakpoint there.
