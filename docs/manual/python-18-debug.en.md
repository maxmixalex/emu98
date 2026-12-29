# Debugger

<a id="section-1"></a>

## Start and control execution

Use the first [two-file example](python-10-modules.en.md#section-3), which defines `twice`. Open `main.py` and follow the definition of `twice`. In `arith.py` press F9 on its `return` line. Return to the entry file and press F5. Execution stops in the imported module with `x` equal to 21.

| Key | Action |
| --- | --- |
| F5 | Send the entry and its dependencies, then debug. Resume when paused. |
| F9 | Toggle a file and line breakpoint. Equal line numbers in other files are independent. |
| F10 | Step over calls in the current frame |
| F11 | Step into a function or module |
| Shift+F11 | Run until this frame returns |
| Shift+F5 | Interrupt and end the session |

With no breakpoints, the debugger pauses on the first executable statement. Blank lines and comments have no executable code.

<a id="section-2"></a>

## Inspect the call stack

Select a frame to inspect its file, line, parameters, locals and captured bindings. Selecting a caller changes the view while execution remains suspended. Variables in inactive frames are read-only.

Dependencies appear as read-only source snapshots during debugging. To change a module, end the session, save the original file, then restart from the entry script. Restart the calculator shell if it still retains earlier definitions.

The stack records calls, so the same source line can occur in more than one frame. In the example below set a breakpoint on `return 0`. At that point there are four active calls to `total`. The innermost call has `n == 0`, followed by callers with `n` equal to 1, 2 and 3.

```python
def total(n):
    if n == 0:
        return 0
    part = total(n - 1)
    return n + part

print(total(3))
```

The callers are waiting for the right-hand side of their assignments. None has finished binding `part`. Step out to see the innermost caller finish that assignment. The remaining calls add 1, 2 and 3 in that order, returning 6 to the script. A value missing from a caller can simply mean execution has yet to reach its first assignment.

<a id="section-3"></a>

## Tracing a failure across files

In the two-file example, change the return expression in `arith.py` to `return x / 0`. Set breakpoints on the call and return lines. At the call, F11 enters `arith.py`. The active frame shows `x` while the preceding frame shows the caller’s local names.

Restore the return expression and send the project again. Keep only the breakpoint on the call. F10 should execute the call and continue in its caller. If execution stops inside the module, check for another breakpoint there.

To isolate the first incorrect value, choose a breakpoint just before the calculation that consumes it. In the original program the caller supplies 21 and expects 42. If `x` is already wrong when `twice` is entered, move the breakpoint to the expression preparing the argument. If `x` is 21, inspect the return expression and then the first line in the caller that uses its result.

A breakpoint inside a function only applies when control reaches that line. A file can be transferred and its definitions executed without any call entering the function body. Put a second breakpoint at the call and inspect the branch condition when the body is skipped.
