# 6. Full grammar and implementation limits

This chapter collects the rules from the preceding chapters using the [notation](macro.en.md) introduced at the beginning of the manual. Before recognizing statements, the parser removes comments and empty lines and collapses white space between words. The grammar retains significant line breaks as `nl`. The end of the file can serve as the final line break.

## Lexical elements

```text
name      ::= initial (letter | number | "_")*
initial   ::= letter | "_" | non_decimal_number
comment   ::= "'" non_newline*
digit     ::= "0" | "1" | "2" | "3" | "4"
            | "5" | "6" | "7" | "8" | "9"
digits    ::= digit+
fraction  ::= digit [digit [digit]]
duration  ::= digits "ms" | digits ["." fraction] "s"
series    ::= '"G"' | '"GII"' | '"GIII"'
```

`letter` and `number` denote Unicode letters and numbers representable by a single UTF-16 code unit. `non_decimal_number` is the subset of `number` excluding decimal digits. Duration literals accept only ASCII digits. `non_newline` denotes any character other than a line break. A source file cannot contain a null character U+0000.

Keywords, properties and names are compared without regard to case. A `name` must also satisfy the [reserved word rules](macro-01-source.en.md). The double quotes in `series` are part of the source. The symbol `key` denotes an entry in the [key table](macro-02-keys.en.md).

## Statements and definitions

```text
file        ::= (statement | sub_def)*
suite       ::= statement*
statement   ::= simple nl | if_stmt | select_stmt
simple      ::= tap_stmt | hold_stmt | wait_stmt
              | call_stmt | "STOP"
tap_stmt    ::= "TAP" key
hold_stmt   ::= "HOLD" key ("," key)* "FOR" duration
wait_stmt   ::= "WAIT" duration
if_stmt     ::= "IF" condition "THEN" nl suite "END IF" nl
condition   ::= test ("AND" test)*
test        ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl
                case+ "END SELECT" nl
case        ::= "CASE" series nl suite
sub_def     ::= "SUB" name nl suite "END SUB" nl
call_stmt   ::= "CALL" name
```

A `suite` may be empty. A selection needs at least one `CASE` even if the branch contains no statements. Only the production for `file` includes `sub_def`, so a procedure cannot be defined inside a block.

## Scope of validation

Emu98 first checks the structure, keywords and arguments of every line. It then resolves each `CALL` and examines the call graph of the entire file. Duplicate definitions, duplicate `CASE` values, duplicate keys in one `HOLD` and recursive calls are errors. The same checks apply to source lines after `STOP` and inside unused procedures.

Key names undergo two checks. The spelling must belong to the set of known names. At playback the calculator must also have the particular key about to be sent. For instance, a `TAP LIGHT` in a branch that is skipped does not require the current model to have a backlight key.

## Implementation limits

| Object | Limit |
| --- | --- |
| Source file | 1 MiB encoded as UTF-8 and 65536 lines after splitting at line breaks |
| Source line and procedure name | 2048 and 64 UTF-16 code units respectively |
| Source nesting | 8 levels. A `SUB`, `IF`, `SELECT` and the active `CASE` each take one level |
| Call depth | 16 pending returns |
| Single duration | 0 to 600000 milliseconds for `WAIT` and 1 to 600000 milliseconds for `HOLD` |
| Recording | 4096 key events, counting presses and releases separately |
| Preview | 4096 operations, counting each execution of `TAP`, `HOLD` or `WAIT` once |
| Control flow between operations | 131071 source line visits while looking for the next operation |

Recording and preview count different units. Holding two keys generates two presses and two releases, which can become one `HOLD` in the source. Conversely, one `WAIT` in a procedure contributes an operation to the preview each time the procedure executes. Playback can continue beyond the preview limit.

The last limit bounds the work needed to reach another key or delay. For instance, repeated calls to empty procedures through several layers of callers can exceed it even without recursion. Neither elapsed emulated time nor the physical size of the file alone determines the number of visits.
