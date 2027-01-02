# Libraries and limits

## Available libraries

Scripts follow Lua 5.4 syntax and scoping. Each run starts in a fresh Lua environment. The available libraries are the base functions, `math`, `string`, `table` and `utf8`. Organize code with local functions and report errors using `assert` and `error`.

There is no filesystem, network or operating system interface. The environment omits `package`, `require`, `debug` and `coroutine`. The base library excludes `load`, `loadfile`, `dofile`, `collectgarbage`, `warn`, `setmetatable` and `rawset`. The string library omits `string.dump`.

## Per-run budgets

| Resource | Default limit |
| --- | --- |
| Source | 1 MiB |
| Lua heap | 16 MiB |
| Lua VM instructions | 10,000,000 |
| Emulated cycles | 10,000,000,000 |
| Console output | 64 KiB |

The source size is fixed. Set the other four budgets in Preferences before execution, with `--lua-limits` in the CLI or with `ScriptLimits` in the Python SDK. Per-pixel logging consumes output rapidly. Compare frame digests first and print only the region that differs.

## Pause and stop

In the **Lua scripts** window, pause and resume to continue the same run. Stop ends it. On normal return, assertion failure or cancellation, Emu98 releases keys still held by the script. Before repeating a run, check that the selected session is still at the expected starting state.
