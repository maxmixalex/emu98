# 4. Statements and evaluation order

```text
separator ::= newline | ":" | "◢"
suite     ::= statement (separator statement)*
```

## Statement boundaries

A line can contain several statements. A separator inside a quoted string is text, as in `"A:B"`. A command spelled with several letters can occupy one [token](basic-02-tokens.en.md) in main memory.

| Form | Evaluation and control |
| --- | --- |
| `expr→target` | Evaluate expr before storing. `A+1→A` reads the old value. |
| `first:second` | Execute in order. The separator does not wait for input. |
| `expr◢` | Display the result and pause. EXE resumes. |
| `"prompt"?→target` | Prompt, read input and store the value. |
| `condition⇒statement` | Execute just the next statement for a nonzero condition. |

## Execution trace

```basic
0→A:0→B
A=1⇒9→B:A+1→A
A=1⇒B+2→B
10×A+B◢
```

| Position | A | B | Reason |
| --- | --- | --- | --- |
| After line 1 | 0 | 0 | Both assignments run |
| After line 2 | 1 | 0 | The false test skips `9→B` |
| After line 3 | 1 | 2 | The true test performs the addition |

The result is 12. Breakpoints refer to execution positions. Several statements on a line can cause several stops on that line.

## Common mistakes

`A=3` compares without storing. Use `3→A` for assignment. Initialise shared variables explicitly. Use [If](basic-05-tests.en.md#if) to guard several statements.

## Statement boundaries

In a production, `sep` stands for a separator. A separator inside a quoted string is data. An output separator displays the preceding result and suspends execution for input. In particular, `A⇒B◢:C◢` conditionally displays B, then displays C unconditionally.

[Table of contents](basic.en.md)　[‹ Expressions and assignment](basic-03-values.en.md)　[Conditional execution ›](basic-05-tests.en.md)
