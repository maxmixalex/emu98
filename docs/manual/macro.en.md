# E98MACRO BASIC reference

A macro sends keystrokes to the emulated calculator in sequence. Check the starting screen before playback, especially when a macro can clear data.

## Statement index

| Syntax | Execution |
| --- | --- |
| [TAP](macro-02-keys.en.md#tap) `key` | Queue one press and release |
| [HOLD](macro-02-keys.en.md#hold) `key [, key …] FOR duration` | Press together and release after a delay |
| [WAIT](macro-03-time.en.md#wait) `duration` | Delay the next operation |
| [IF](macro-04-branches.en.md#if) `test [AND test …] THEN` | Run the block if every test passes |
| [SELECT CASE](macro-04-branches.en.md#select-case) `Calc.Rom.Series` | Dispatch by firmware series |
| [SUB](macro-05-calls.en.md#sub) `name`　[CALL](macro-05-calls.en.md#call) `name` | Declare and invoke a procedure |
| [STOP](macro-05-calls.en.md#stop) | End the whole macro |

Brackets enclose optional syntax. An ellipsis marks repetition. Choose `key` from the [key table](macro-02-keys.en.md). Express `duration` in ms or s. The read-only properties are `Calc.IsOn` and `Calc.Rom.Series`.

## Topics

| Topic | Reference |
| --- | --- |
| [Files and tokens](macro-01-source.en.md) | Lines, comments, identifiers and storage |
| [TAP, HOLD and key names](macro-02-keys.en.md) | Single keys, chords and model differences |
| [WAIT and timing](macro-03-time.en.md) | Units, bounds and synchronization |
| [Conditions and families](macro-04-branches.en.md) | Calc properties, IF, AND and SELECT CASE |
| [Procedures and termination](macro-05-calls.en.md) | SUB, CALL, STOP and call depth |
| [Recording and diagnostics](macro-06-playback.en.md) | Preview, playback and troubleshooting |
| [Grammar and limits](macro-07-grammar.en.md) | Productions, file limits and execution bounds |
