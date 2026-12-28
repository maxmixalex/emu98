# 6. Full grammar and implementation limits

The grammar below omits insignificant whitespace and blank lines. A newline is implicit at the end of a non-empty final line. A key is a key name from the table in chapter 2.

```text
file      ::= (statement | sub_def)*
suite     ::= statement*
statement ::= (tap_stmt | hold_stmt | wait_stmt | call_stmt | stop_stmt) nl
            | if_stmt | select_stmt
name       ::= (letter | "_") (letter | digit | "_")*
comment    ::= "'" non_newline*
nl         ::= [comment] newline
tap_stmt  ::= "TAP" key
hold_stmt ::= "HOLD" key ("," key)* "FOR" duration
wait_stmt ::= "WAIT" duration
duration  ::= digits "ms" | digits ["." fraction] "s"
digits    ::= digit+
fraction  ::= digit [digit [digit]]
if_stmt     ::= "IF" condition "THEN" nl suite "END IF" nl
condition   ::= test ("AND" test)*
test        ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl case+ "END SELECT" nl
case        ::= "CASE" series nl suite
series      ::= '"G"' | '"GII"' | '"GIII"'
sub_def   ::= "SUB" name nl suite "END SUB" nl
call_stmt ::= "CALL" name
stop_stmt ::= "STOP"
```

## Limits

| Resource | Maximum |
| --- | --- |
| File | 1 MiB, 65,536 lines |
| Line | 2,048 UTF-16 code units |
| Block nesting | 8 levels including CASE |
| Calls | 16 levels |
| Delay or hold | 600 seconds |
| Recorder or preview | 4,096 key events or preview actions |
| Between actions | Playback stops on reaching 131,072 processed lines. |

## Static restrictions

The parser resolves calls against all top-level definitions, including later definitions. Two definitions cannot bind the same name. A branch belongs to its innermost SELECT. A CASE label can occur only once within a SELECT.

[Table of contents](macro.en.md)　[‹ Procedure definitions and calls](macro-05-calls.en.md)　[The recorder and the player ›](macro-07-playback.en.md)
