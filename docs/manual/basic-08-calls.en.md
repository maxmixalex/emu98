# 8. Subprograms and termination

```text
call   ::= "Prog" quoted_name
exit   ::= "Return" | "Stop"
```

| Command | Next instruction |
| --- | --- |
| `Prog "AREA"` | First statement of AREA in main memory. |
| `Return` | After Prog in the caller. In the main program this ends the run. |
| `Stop` | End the entire run at any call depth. |

## Passing values in variables

Prog takes a quoted program name. Here A carries the radius and S carries the resulting area. First save this subprogram as **AREA** and send it to main memory.

```basic
π×A²→S
Return
```

Create the caller as a separate program. Enter 2 to display the value of 4π.

```basic
?→A
Prog "AREA"
S◢
```

Reaching the end of a subprogram also returns. All calls share variables. Reusing a caller's counter changes its loop. For Go ERROR, check the [name encoding](basic-02-tokens.en.md).

## Effects of a call

`Prog` saves the position following the call. The callee shares scalar variables, lists, matrices and display settings with the caller. `Return` restores the saved position. `Stop` discards the whole chain of calls. The end of a subprogram has the effect of returning to its caller.

[Table of contents](basic.en.md)　[‹ Labels and transfers of control](basic-07-labels.en.md)　[Text input and output ›](basic-09-console.en.md)
