# 7. Recording, preview and playback

Use **Tools → Keyboard macros** to record a sequence or play an existing file. A recording preserves the order and timing of the keystrokes. Open it in the macro manager to shorten pauses, extract repeated actions into procedures or supply different actions for different calculators.

## 7.1. Recording input

Begin on the calculator screen from which playback will start. Choose **Record keyboard macro**, operate the calculator with the mouse or host keyboard, then choose **Stop and save macro**. Timing begins at the first key event. Time spent waiting for that first key adds no initial `WAIT`.

The recorder tracks which keys are down and how many emulated milliseconds the set remains unchanged. For example, hold [[key:RIGHT]] for 300 milliseconds, release it, pause for 200 milliseconds and hold [[key:EXE]] for 60 milliseconds. The resulting file contains three statements.

```basic
HOLD RIGHT FOR 300ms
WAIT 200ms
HOLD EXE FOR 60ms
```

A press and release with no whole emulated millisecond between them produces a `TAP`. The recorder retains up to 600 seconds per interval. When keys overlap, each change to the set of keys starts a new interval.

```basic
HOLD UP FOR 30ms
HOLD UP, RIGHT FOR 120ms
HOLD RIGHT FOR 40ms
```

Here [[key:UP]] went down first. After 30 milliseconds [[key:RIGHT]] joined it. The two stayed down together for 120 milliseconds and then [[key:RIGHT]] remained down alone. If the intention was to press both keys together, keep only the middle `HOLD`.

## 7.2. Reading the preview

Select a file in **Manage keyboard macros** and switch to **Preview**. The rows follow the structure of the source. Conditional blocks and procedures can be folded. To display the keycaps from the current skin, enable **Show skin keys in macro preview** under **Preferences → Keyboard**.

![Conditions, keystrokes and timing in the macro manager](images/macro.en.png)

| Column | Meaning |
| --- | --- |
| Line | Source line number, counting comments and blank lines |
| Time (ms) | Sum of the durations of preceding `HOLD` and `WAIT` operations at the first execution of this action or call |
| Operation | The key, duration or meaning of a control statement. A trailing `× n` indicates that the line ran n times |

A procedure appears where it is defined. Because execution follows each `CALL`, the times need not increase down the page. The preview records the time of the first execution and increments the count on subsequent executions. Beyond the [preview limit](macro-06-grammar.en.md), only the first part of the execution is shown.

> [!NOTE]
> The preview sends no keystrokes. It uses the power state and series at preview time for the whole macro. With no ROM loaded, `Calc.IsOn` is false and no `CASE` matches. The player reads the current state each time it reaches a conditional statement.

For example, the following macro presses [[key:AC/ON]] and checks the power state a second later. A preview generated while the calculator is off marks the last tap as skipped. During playback, if the calculator has switched on by then, the player taps [[key:MENU]].

```basic
TAP AC/ON
WAIT 1s
IF Calc.IsOn THEN
    TAP MENU
END IF
```

## 7.3. Playing and stopping a macro

During playback the top right of the window shows the current operation and source line. Stopping cancels queued taps and releases held keys. Input, calculations and file operations already completed on the calculator remain in effect.

To prevent manual input from interfering with playback, enable **Disable calculator input during macro playback** under **Preferences → Keyboard**. This applies to both mouse and keyboard input. The stop button remains available.

> [!WARNING]
> The built-in OS ERROR macros require a cold start. They discard volatile RAM and retain virtual flash. Factory self-tests and resets can erase calculator data. Save a state before running these macros.

## 7.4. Diagnosing playback problems

If the editor reports a syntax error, press **F8** to go to the diagnostic. For an error on an `END` line, also check the matching opening statement. Use **F12** on a procedure name to go to its definition. All branches must pass syntax checks.

If a valid macro gives a different result from the original recording, locate the first operation where the screens diverge. Check the starting application, input mode and shift state, then the preceding delay. To give a menu more time to appear, adjust the `WAIT` after the key that opens it. If a cursor moves too far, shorten the `HOLD` or replace it with individual `TAP` statements.

For an unknown key after switching models, check the layout in the [key table](macro-02-keys.en.md). The keyboard shortcut manager maps host keys to existing calculator keys. It cannot add physical keys to the calculator.
