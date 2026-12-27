# E98MACRO BASIC reference

A macro sends keystrokes to the emulated calculator in sequence. Check the starting screen before playback, especially when a macro can clear data.

## Command summary

| Task | Form |
| --- | --- |
| Tap or chord | `TAP EXE` or `HOLD SHIFT, RIGHT FOR 1s` |
| Delay | `WAIT 250ms` |
| Test power | `IF Calc.IsOn THEN` |
| Branch by family | `SELECT CASE Calc.Rom.Series` |
| Call or end | `CALL Add` or `STOP` |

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
