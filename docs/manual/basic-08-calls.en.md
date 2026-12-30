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

## Calls and returns

A call to `Prog` saves the position following the call and begins at the first statement of the named program. Reaching its end or executing `Return` resumes at the saved position. A subprogram can in turn call another program.

Suppose RING needs the area between circles of outer radius A and inner radius B. Use AREA twice, saving the first result before making the second call.

```basic
"OUTER"?→A
"INNER"?→B
Prog "AREA"
S→T
B→A
Prog "AREA"
T-S◢
```

With inputs 5 and 3, the first call sets S to 25π and the second sets S to 9π. T preserves the first result, so the program displays the numerical value of 16π. A now holds the inner radius. Save the outer radius before `B→A` if a later calculation needs it.

## Nesting and shared variables

Calls can be nested ten levels deep. The two calls to AREA use the same level because the first has returned before the second begins. Calling the main program again with `Prog` consumes another level and repeated calls eventually raise Nesting ERROR. Use `Return` to go back one level.

Changes to variables, lists, matrices and display settings survive a return. In particular, avoid overwriting an active [loop variable](basic-06-loops.en.md#for) in a subprogram.
