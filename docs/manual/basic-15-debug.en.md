# 15. Source locations and breakpoints

## Link commands

`Send(` and `Receive(` use device protocols. For the 38k family, both endpoints must agree on protocol and data type and coordinate sends and receives. A receive operation can wait for its peer.

| Stage | Command |
| --- | --- |
| Open port | `OpenComport38k` |
| Send a value | `Send38k A` |
| Receive into variable or list | `Receive38k B` |
| Close port | `CloseComport38k` |

## Program editor shortcuts

These built-in shortcuts apply while the source editor has focus.

| Task | Key |
| --- | --- |
| Request parameter hints | Ctrl+Shift+Space |
| Cycle through available overloads | Alt+↑ / Alt+↓ |
| Adjust font size | Ctrl+wheel |
| Restore default font size | Ctrl+0 |
| Complete, go to definition | Ctrl+Space, F12 |
| Toggle breakpoint | F9 or click the gutter |
| Edit expression or hit count | Shift+F9 or right-click a breakpoint |
| Send and start via PRGM, resume when paused | F5 |
| Step over, into, out | F10, F11, Shift+F11 |
| Stop debugging | Shift+F5 |

Without breakpoints, execution pauses at the first executable statement. Split compound lines to set independent breakpoints.

## Error lookup

| OS message | Check first |
| --- | --- |
| **Syntax ERROR** | Command spelling, separators, quotes, brackets and block endings |
| **Go ERROR** | Local labels, stored [subprograms](basic-08-calls.en.md) and name encoding |
| **Dim ERROR** | [List and matrix](basic-10-arrays.en.md) sizes and indices |
| **Ma ERROR** | Divisors, function domains and numeric ranges |

## Conditional breakpoints

Click the margin next to a line number to set a breakpoint. Right-click the marker to edit its expression or hit count. To inspect the third term of a sum, set a breakpoint on `S+I→S` and enter `I=3`.

```basic
0→S
For 1→I To 5
S+I→S
Next
S◢
```

The program stops before executing that line. I is 3 and S is still the sum of the first two terms, 3. Step once and S becomes 6. When the starting value or step varies, choose a hit count of 3 to stop on the third visit regardless of I.

The debugger evaluates conditions using scalar variables, literals, arithmetic, comparisons and logical operations, for example `I≥3 And S<10`. Conditions cannot assign values, call functions or use subscripts. To inspect a list element, read it into a variable in the program and test that variable on the following line.

## Finding and replacing text

`Ctrl+F` opens Find and `Ctrl+H` expands Replace. Use `F3` and `Shift+F3` to move between matches. Replace individual occurrences when reviewing a change to a program name or variable. Check the match count before Replace All. One `Ctrl+Z` undoes the entire replacement.
