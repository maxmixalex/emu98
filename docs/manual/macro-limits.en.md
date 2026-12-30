# File and execution limits

## How large can a file be?

Source takes at most 1 MiB in UTF-8 and up to 65536 lines. A line can contain up to 2048 UTF-16 code units and must contain no null characters. File size counts bytes while names and lines count code units.

## How do nesting and call depth differ?

Blocks may nest eight levels deep. `SUB`, `IF`, `SELECT` and the current `CASE` each occupy a level. Call depth counts outstanding `CALL` statements, up to 16 at a time. Even empty procedures involve calls. Undefined names, duplicate definitions and recursive calls are checked in unselected branches as well.

## Why do recording and preview counts differ?

A recording holds up to 4096 key events, counting presses and releases separately. The preview expands up to 4096 actions. Pressing and releasing a chord generates several events but may produce a single `HOLD`. Conversely, one `WAIT` in a procedure called three times contributes three actions.
