# Sessions and time

## Choosing a session

A live run operates directly on the calculator in the window. Instructions, key events and memory writes that have already taken effect remain in effect when execution stops. Save the state first if you need to return to the starting point.

An isolated session takes a copy of the starting state, runs the same host functions on the copy and discards the copy at the end. Use it to compare input sequences or investigate part of a program's execution. The caller still receives output and errors.

The script manager and recent scripts use the session selected in the Lua scripts pane. A script in the program editor has its own run target. Eject an external SD image before starting an isolated session. A writable external image would be shared with the original calculator.

The caller selects the session. On the command line, `--lua file.lua` selects the file and `--isolated` requests a copy. In the Python SDK, `execute_lua(source, isolated=True)` takes a source string. Assertions in a script do not change its target.

## Two counters

Lua runs on the host, while calculator instructions run in the emulator. Iterating a Lua loop has no fixed correspondence to calculator time. `run` specifies a cycle budget directly, `wait` converts a duration to cycles, and `tap` and `hold` also consume cycles. With `press` and `release`, arrange the intervening time explicitly.
