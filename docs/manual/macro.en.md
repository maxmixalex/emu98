# E98MACRO BASIC language reference

E98MACRO BASIC plays calculator keystrokes. A macro has a sequence of main statements and optional subroutines. Keys act on the current calculator session. Their effects depend on which screen is open.

Choose **Tools → Keyboard macros → Manage keyboard macros** to create a macro or use **Save as** to copy a built-in. The question mark on the editor toolbar opens this page. The upper right of the main toolbar shows the current action and its source line. The stop button beside it cancels queued taps and releases keys held by the macro.

## Files, lines and comments

Personal macros live in the macro folder of your data directory. The filename without **.e98macro** gives the display name. Save the file as UTF-8 with LF or CRLF line endings. Write one instruction or block marker per line. Statements cannot share a line or continue onto the next. Empty lines and indentation have no effect.

An **apostrophe** starts a comment that extends to the end of the line. Keywords, key labels, properties, series strings and subroutine names are case-insensitive. Separate adjacent words with spaces or tabs.

```basic
' Tap two keys in sequence
TAP 7
TAP EXE   ' Evaluate
```

## Grammar

Lowercase names stand for syntax elements. Square brackets indicate an optional part, braces enclose zero or more repetitions, and a vertical bar separates alternatives. The symbol nl denotes a line ending. The final newline is optional. Omit the grammar notation from your source.

```text
file       = { statement | sub }
block      = { statement }
statement  = TAP key nl
           | HOLD key { , key } FOR duration nl
           | WAIT duration nl
           | STOP nl
           | CALL name nl
           | IF condition THEN nl block END IF nl
           | SELECT CASE Calc.Rom.Series nl
             branch { branch } END SELECT nl
branch     = CASE series nl block
sub        = SUB name nl block END SUB nl
condition  = test { AND test }
test       = Calc.IsOn | Calc.Rom.Series <> series
series     = "G" | "GII" | "GIII"
duration   = digits ms | digits [ . fraction ] s
```

Blank lines and comments are valid throughout a file. The symbol digits stands for one or more decimal digits, and fraction for one to three decimal digits. Write the digits, decimal point and unit together without spaces. The symbol name denotes a subroutine name and key denotes a label from the key list below.

## TAP

**TAP** presses one key and releases it automatically. Put each successive tap on its own line. Spell out arrow key names and use symbols for arithmetic keys.

```basic
TAP 2
TAP +
TAP 3
TAP EXE
```

Taps enter the calculator's input queue. Allow time for the operating system to change screens, turn on or turn off.

## HOLD and FOR

**HOLD** presses one or more keys together and releases them together after the duration given by **FOR**. Separate keys with commas. Each key may appear once. A hold must last at least 1 millisecond and at most 600 seconds.

```basic
HOLD DOWN FOR 500ms
HOLD SHIFT, RIGHT FOR 1.3s
```

A comma in key position represents the comma key. Use TAP , to tap it alone. In the following example the first comma separates the keys and the second represents the key.

```basic
HOLD SHIFT, , FOR 200ms
```

## WAIT and duration units

**WAIT** sends no further keys for the specified amount of emulated time. Timing starts when execution reaches the instruction. Any taps already in the queue can finish during the wait. A wait may last from zero to 600 seconds.

**ms** specifies whole milliseconds. **s** specifies seconds with up to three decimal places. Each line below waits for 2450 milliseconds. A missing unit, a negative value, exponential notation or excess precision causes an error.

```basic
WAIT 2450ms
WAIT 2.45s
```

The calculator clock controls timing. Higher emulation speeds shorten the wait in real time. Pausing emulation stops playback.

## Read-only Calc properties

**Calc.IsOn** is a Boolean. It is true when the display is enabled and the processor is out of deep standby. The IF statement reads it at execution time. After sending the power-off keys, allow time for the operating system to turn off before checking this property.

**Calc.Rom.Series** is a string identifying the active ROM family. The original fx-9860G series uses "G", the fx-9860GII series uses "GII" and the fx-9860GIII series uses "GIII". Both SH3 and SH4 versions of GII report "GII". Selecting a skin does not change this value.

Write properties directly in a condition or selector without parentheses. With no ROM open you can edit and preview scripts. Preview then assumes a powered-off calculator with an unknown series.

## IF, AND and END IF

**IF** runs a block conditionally. Write **THEN** at the end of the condition line and **END IF** on a line of its own. Test Calc.IsOn directly or use **<>** to test whether the series differs from a double-quoted string. Join tests with **AND**. Execution enters the block when every test passes. Otherwise it continues after END IF.

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

Use SELECT CASE to test for a specific series. There is no ELSE clause, variable assignment or general expression evaluator.

## SELECT CASE and END SELECT

**SELECT CASE** selects a branch by Calc.Rom.Series. Each **CASE** takes a single series string. A selection requires at least one branch and each series may occur once within it. **END SELECT** closes the entire selection.

The selector reads the series once on entry. After the matching branch finishes, execution continues after END SELECT. No other branch runs. If there is no match, the entire block is skipped.

```basic
SELECT CASE Calc.Rom.Series
    CASE "GIII"
        TAP F1
    CASE "GII"
        TAP 5
END SELECT
```

## SUB, CALL and END SUB

**SUB** declares a parameterless subroutine at file level. Begin a name with a letter or underscore, followed by letters, digits or underscores. Names can contain up to 64 UTF-16 code units and must be unique. Keywords and Calc are reserved.

**CALL** enters the first line of a subroutine. **END SUB** returns to the line after CALL. A declaration may precede or follow the call. Main execution skips declarations. A subroutine may call another one. Direct and indirect recursion are invalid.

```basic
CALL TwoSevens
TAP EXE

SUB TwoSevens
    TAP 7
    TAP 7
END SUB
```

## STOP

**STOP** ends the entire macro, even from inside a subroutine. It is optional at the end of the main program. This example ends on a first-generation calculator and taps MENU on GII or GIII.

```basic
IF Calc.Rom.Series <> "GII" AND Calc.Rom.Series <> "GIII" THEN
    STOP
END IF
TAP MENU
```

## Key labels

The standard keypad and the fx-FD10 Pro share these labels. A label containing a slash or underscore represents a single physical calculator key. Computer keyboard shortcuts do not affect these names.

```text
F1 F2 F3 F4 F5 F6
SHIFT OPTN MENU AC/ON ALPHA EXIT DEL
UP DOWN LEFT RIGHT
0 1 2 3 4 5 6 7 8 9
+ - * / . , SQUARE EXE
```

The standard graphing keypad also has the following keys. XTT selects the variable, FD switches between fraction and decimal forms, NEG enters a negative sign and the minus key performs subtraction.

```text
VARS XTT LOG LN SIN COS TAN FRAC FD
( ) STORE ^ EXP NEG
```

The fx-FD10 Pro also has the following keys. The three SIDE labels denote the side up, down and execute keys.

```text
PROG DMS ANS SIDE_UP SIDE_DOWN SIDE_EXE
```

## Recording, preview and errors

The recorder measures emulated milliseconds. Whenever the set of held keys changes, the preceding interval becomes a HOLD or, if idle, a WAIT. A press and release less than one emulated millisecond apart become a TAP. Recording accepts up to 4096 press or release events. Each interval is capped at 600 seconds.

Preview evaluates branches against the current calculator state without sending any keys. The time column shows the sum of HOLD and WAIT durations before the first execution of each line. A count marks repeated actions. Preview samples up to 4096 actions. Actual playback reads live state, so earlier keys may change later decisions.

Each file can use up to 1 MiB and 65536 lines. A line may contain up to 2048 UTF-16 code units. Blocks can nest eight levels deep including CASE levels. Calls can nest 16 levels deep. Execution stops if it encounters 131072 source lines between consecutive key or wait operations.

Saving or playing checks every branch, including inactive ones. Unknown keys, duplicate cases and missing subroutines report a source line. Press F8 to jump to the error. Press F12 or Ctrl+click a subroutine name to jump to its declaration.

## Example and precautions

Open an empty input line in RUN or RUN-MAT. The following example enters and evaluates 2 + 3 on a powered-on GII or GIII calculator. Macros operate the live calculator, so always check the starting screen before playback.

```basic
IF Calc.Rom.Series <> "GII" AND Calc.Rom.Series <> "GIII" THEN
    STOP
END IF

IF Calc.IsOn THEN
    CALL Add
END IF

SUB Add
    TAP 2
    TAP +
    TAP 3
    TAP EXE
END SUB
```

The built-in OS ERROR recipe needs a cold restart. Emu98 asks for confirmation first. Personal copies only play their keys. The built-in self-test can erase calculator data. Make a backup before playing it. When Emu98 recognizes the GIII factory self-test sequence it asks for confirmation before sending the final key.
