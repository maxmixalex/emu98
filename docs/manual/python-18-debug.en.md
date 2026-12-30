# Debugger

A program may pass through module initialization and dozens of invocations of the same function. At each stop the debugger relates the file and line number to the source and shows the invocations that have yet to return. This lets you inspect values partway through the computation and distinguish variables of the same name in different calls.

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

Stepping is relative to the current invocation. At `answer = twice(n) + 1` use F11 to inspect the argument received by `twice` or F10 to see the result of the assignment. An enabled breakpoint encountered during the call can still stop execution inside the function. Use Shift+F11 to return to the caller once the behavior of the function is clear.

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

A program converts an interval in seconds to a rate per minute. Most readings give ordinary rates. Occasionally a zero interrupts the calculation at the division. These two files separate conversion from the selection of readings.

**rates.py**

```python
def per_minute(seconds):
    return 60 / seconds
```

**main.py**

```python
import rates

for interval in [2, 3, 0, 4]:
    if interval > 0:
        print(rates.per_minute(interval))
    else:
        print("missing")
```

Here zero denotes a missing reading. A breakpoint on `return` in `rates.py` sees `seconds` take the values 2, 3 and 4. To see what happens to zero, stop on the `if` line in `main.py`. The third visit finds `interval` equal to zero. F10 follows the `else` branch and there is no `per_minute` frame for this iteration.

Separating the conversion from its caller also helps with units. For input measured in milliseconds, the result 0.24 from `per_minute(250)` is arithmetically correct. Looking outward from the function frame reveals that the caller supplied milliseconds as seconds. Converting at the input end with `rates.per_minute(interval / 1000)` gives 240 per minute and lets other callers continue using seconds.
