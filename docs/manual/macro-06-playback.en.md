# Recording and diagnostics

## Recorded actions

The recorder samples held keys in emulated milliseconds. A stable group becomes `HOLD`, an idle interval becomes `WAIT`, and a tap shorter than a millisecond becomes `TAP`. Changes in a chord create separate holds.

## Preview and playback

Preview follows the state at opening without sending keys. Times accumulate HOLD and WAIT intervals before the first execution of a line. Without a ROM the display is treated as off and the family as unknown. Playback reads the state again at each condition.

The upper-right corner shows the current action and source line. Stop cancels queued keys and releases held keys. Actions already processed by the calculator remain in effect.

The built-in OS ERROR macro requires a cold start. Self-tests and resets can erase data. Save a state before playback.

## Diagnostics

| Symptom | Check |
| --- | --- |
| No input | Verify power, initial screen, branch selection and delays. |
| Unknown key | Check slashes and underscores against the [key list](macro-02-keys.en.md). |
| Unclosed block | Match each opening line with the proper END statement. |
| Unknown procedure | Use F12 to navigate and verify spelling and declaration scope. |

All branches are checked. Press **F8** to go to a diagnostic.

[Contents](macro.en.md)　[‹ Procedures and termination](macro-05-calls.en.md)　[Grammar and limits ›](macro-07-grammar.en.md)
