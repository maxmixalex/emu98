# 1. Source files and lexical analysis

## Lines and comments

Files use UTF-8. LF and CRLF both terminate lines. The last line may omit its terminator. Each simple statement occupies one line. Statements cannot span lines or be joined by a colon. Runs of spaces and tabs between words count as one space. Leading whitespace has no effect on block structure.

A single quote begins a comment extending to the end of the line. Blank lines and comment lines count towards diagnostic line numbers without executing. Series values require double quotes. In `CASE 'GII'` the apparent value is a comment.

## Names and reserved words

Procedure names consist of letters, numbers and underscores. The first character cannot be a decimal digit. Characters are tested as UTF-16 code units and a name may contain up to 64 units. Keywords, properties, series values, units, key names and procedure names are case-insensitive. The following names are reserved.

```text
AND ASSERT CALL Calc CASE DOWN END FOR HOLD IF LCD
MEM REG RUN SELECT STOP SUB TAP THEN UP WAIT
```

## Program structure

```text
file      ::= (statement | sub_def)*
suite     ::= statement*
statement ::= simple nl | if_stmt | select_stmt
simple    ::= tap | hold | wait | call | "STOP"
            | run | down | up | assertion
```

`nl` denotes end of line. Blank lines and comments have been omitted. Statements and procedure definitions may alternate at file scope. Execution begins with the first top-level statement. Syntax and procedure references are checked throughout the file before sending keys or running a test.
