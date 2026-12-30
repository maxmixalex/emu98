# e98macro BASIC documentation

Emu98 records calculator keystrokes in e98macro BASIC. A single `.e98macro` file can describe a demonstration, including how long to hold a group of keys and where to pause for a change of screen. Emu98 interprets the file on the host computer and sends the keystrokes to the emulated calculator.

## A first macro

Open RUN-MAT on the calculator and start with an empty input line. Choose **Tools → Keyboard macros → Manage keyboard macros**, create a macro and enter the following lines in the editor.

```basic
TAP 1
TAP 2
TAP *
TAP 3
TAP EXE
```

Save and play the macro. The calculator receives [[key:1]], [[key:2]], [[key:*]], [[key:3]] and [[key:EXE]] in that order and displays `36`. Change the fourth line to `TAP 4` and play it again from an empty input line. The result is now `48`.

On the main menu the same digit keys select menu items. The meaning of each keystroke depends on the current state of the calculator. To use one macro on several models, select a sequence of keys according to `Calc.Rom.Series`. To send keys only when the calculator is on, test `Calc.IsOn`.

## Language reference

- [1. Source files and lexical analysis](macro-01-source.en.md)  Lines, comments, names and keywords
- [2. Key statements](macro-02-keys.en.md)  Taps, holds, combinations and a table of key names
- [3. Time and delays](macro-03-time.en.md)  Durations, the emulated clock and the key queue
- [4. Conditional statements](macro-04-branches.en.md)  Testing power and selecting a ROM series
- [5. Procedures and termination](macro-05-calls.en.md)  Definitions, calls, returns and termination
- [6. Full grammar and implementation limits](macro-06-grammar.en.md)  Productions, static checks and limits

## Using macros in Emu98

- [7. Recording, preview and playback](macro-07-playback.en.md)  Editing a recording, reading the timeline and diagnosing problems

## Notation

The picture [[key:EXE]] denotes a physical key on the calculator. `EXE` is its name in the source file. The picture changes with the selected skin. In the examples `*` and `/` denote the multiplication and division keys respectively.

A grammar rule defines the symbol to the left of `::=` in terms of the symbols on the right. Quotation marks enclose literal text. Adjacent symbols occur in sequence and `|` separates alternatives. Square brackets enclose an optional part. Parentheses group symbols. A suffix `*` allows zero or more occurrences and `+` requires one or more.
