# Execution and results

## Why does playback differ from the recording?

A macro records keys and timing. Check the initial application, cursor, input mode and shift state. Find the first step at which the results differ. If a menu is still opening, place `WAIT` after the command that opens it. If a cursor key moves too far, shorten `HOLD` or use separate taps.

## Why are the calculator values unchanged after a test?

A test starts from a copy of the current state. Input and execution occur in that copy. Inspect results with [ASSERT](macro-assert.en.md). Disconnect communication links before running a test. To operate the visible calculator, check the file for any remaining test-only statements.

## Can I open a command-line replay file?

The command-line option `--replay` reads a separate replay recording. The program editor uses `.e98bas` source files with statements describing keys and waits. Renaming a file does not convert its contents.
