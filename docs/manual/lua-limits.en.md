# Libraries and limits

## Available libraries

Scripts follow Lua 5.4 syntax and scoping. Each run starts in a fresh Lua environment. The available libraries are the base functions, `math`, `string`, `table` and `utf8`. Organize code with local functions and report errors using `assert` and `error`.

There is no filesystem, network or operating system interface. The environment omits `package`, `require`, `debug` and `coroutine`. The base library excludes `load`, `loadfile`, `dofile`, `collectgarbage`, `warn`, `setmetatable` and `rawset`. The string library omits `string.dump`.

## Per-run budgets

| Resource | Limit |
| --- | --- |
| Source | 1 MiB |
| Lua heap | 16 MiB |
| Lua VM instructions | 10,000,000 |
| Emulated cycles | 10,000,000,000 |
| Console output | 64 KiB |

The 600-second limit per wait and the cumulative cycle budget are checked separately. For long polling loops, estimate cycle consumption using the target clock rate. Printing every pixel can exhaust the console budget quickly. For static displays, consider printing a digest.

## Pause and stop

In the **Lua scripts** window, pause and resume to continue the same run. Stop ends it. On normal return, assertion failure or cancellation, Emu98 releases keys still held by the script. Before repeating a run, check that the selected session is still at the expected starting state.
