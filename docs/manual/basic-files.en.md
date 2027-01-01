# Program names, source files and main memory

## Program names

PRGM lists records from the PROGRAM group of main memory by name. A program called `circle-area.bas` on the computer might be called `CIRCLE` on the calculator. Call it from another program with `Prog "CIRCLE"`. After renaming it, update the [Prog statements](basic-08-calls.en.md) that refer to that name.

A name occupies 1 to 8 calculator bytes. A two-byte symbol takes two positions. When a call fails to find its target, compare the name with the PRGM entry. Pay particular attention to hyphens, subtraction signs and unary minus signs. The [token table](basic-02-tokens.en.md) assigns a different code to each of these similar shapes.

## File formats

| File | Contents | Typical use |
| --- | --- | --- |
| `.bas` | UTF-8 text | Editing, comparing revisions and exchanging source |
| `.g1m` / `.g2m` | A collection of main memory records | Preserving names and token encodings and transferring data such as lists alongside a program |

Drop the file into the editor. Choose a program from the archive tree on the left to open it in a tab. Writing the record back preserves the other entries. Saving as source gives you only the current program. If it calls another program with `Prog` or reads from a particular list, transfer those records as well.

## Running on the calculator

An existing copy on the calculator can change independently of the file on the computer. Check the destination name before sending the program. Run it in PRGM or press F5 in the editor to start [debugging](basic-15-debug.en.md).
