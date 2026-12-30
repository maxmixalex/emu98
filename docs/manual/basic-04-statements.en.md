# 4. Statements and evaluation order

```text
sep   ::= newline | ":" | "◢"
suite     ::= statement (sep statement)*
```

## Statement boundaries

A line can contain several statements. A separator inside a quoted string is text, as in `"A:B"`. A command spelled with several letters can occupy one [token](basic-02-tokens.en.md) in main memory.

| Form | Evaluation and control |
| --- | --- |
| `expr→target` | Evaluate expr before storing. `A+1→A` reads the old value. |
| `first:second` | Execute in order. The separator does not wait for input. |
| `expr◢` | Display the result and pause. [[key:EXE]] resumes. |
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

## Continuing after a display

```basic
"RADIUS"?→R
π×R²◢
2×π×R◢
```

The first pause displays the area of the circle. Press [[key:EXE]] to resume at the statement after `◢` and calculate the circumference from the same radius. Replacing the first `◢` with a newline leaves the area calculation in place but lets execution proceed directly to the circumference.

## Statements and source lines

```basic
A+1→A:A²→B
```

With an initial value of 3, the first statement writes 4 to A and the second stores 16 in B. To inspect A between the two writes, replace the colon with a newline and set a [breakpoint](basic-15-debug.en.md) on the second line. This substitution only applies to colons outside strings.
