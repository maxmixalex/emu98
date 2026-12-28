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

[Table of contents](basic.en.md)　[‹ Statistics and matrix operations](basic-14-transform.en.md)
