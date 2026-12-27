# E98MACRO BASIC keyboard macros

Choose **Tools → Keyboard macros → Manage keyboard macros**. Create a macro or copy an existing one. Write the script on the **Editor** tab and save it as a UTF-8 **.e98macro** file. During playback, the toolbar shows the current source line at the upper right. Click the stop button beside it to cancel playback and release the keys.

## Try a macro

Open RUN or RUN-MAT on the calculator. This example presses 2, plus, 3 and EXE in sequence if the calculator is on.

```basic
IF IsOn() THEN
    TAP 2 + 3 EXE
END IF
```

## Keys and timing

**TAP** presses keys in sequence. **PRESS** holds a group of keys together. **RELEASE** releases the specified keys. **RELEASE ALL** releases all keys held by the macro. Release every key before the script ends.

**WAIT** uses the calculator clock. **HOLD** combines a press, a wait and a release. For example, **HOLD SHIFT FOR 0.25s** keeps SHIFT down for 250 milliseconds. Times default to milliseconds. You can also use ms or s. Each delay can last up to 600 seconds.

**RESTART** can only be the first instruction executed. After confirmation, it discards volatile RAM, preserves virtual flash and restarts the calculator.

## Read ROM and device information

Use **IF** and **THEN** to start a condition. Add **ELSE** for an alternative, then close the block with **END IF**. This example presses MENU on SH3 calculators with an SD slot and EXIT on other calculators.

```basic
IF CpuArch() = "SH3" AND HasSD() THEN
    TAP MENU
ELSE
    TAP EXIT
END IF
```

**IsOn()** checks whether the calculator is on. **ExamMode()** checks whether examination mode is active. **HasSD()** returns TRUE if an SD slot was detected and FALSE if it is absent or unknown.

**RomSeries()** returns a series name such as "GII" or "GIII". **RomId()** returns the ROM hardware identifier. **OsVersion()** returns the operating system version. These functions return an empty string for unknown values.

**CpuArch()** returns "SH3" or "SH4A". **CpuModel()** returns the processor model. **RamBytes()** and **FlashBytes()** return RAM and flash capacity in bytes.

Combine TRUE, FALSE, parentheses, comparisons (=, <>, <, >, <=, >=) and logical operators NOT, AND and OR. Use double quotes for strings. String comparisons ignore case.

## Loops, functions and comments

**REPEAT 3** runs the instructions up to **NEXT** three times. Omit the count to repeat until stopped. Each iteration should press a key or wait. Playback executes iterations on demand. Preview samples a limited number of steps.

```basic
' Tap the arrow key repeatedly
FUNCTION Move(k AS Key, n AS Integer)
    REPEAT n
        TAP k
        WAIT 150ms
    NEXT
END FUNCTION
CALL Move(RIGHT, 3)
```

Define a function with **FUNCTION** and invoke it with **CALL**. You can call a function before its definition. Parameter types are optional. Available types are Key, Duration, Integer, String and Boolean. Recursive calls are invalid. An apostrophe starts a comment. You can also start a comment line with REM.
