# 7. Program calls and termination

```text
call ::= "Prog" quoted_name
exit ::= "Return" | "Stop"
```

## Prog

`Prog` saves the continuation point and starts the named program. Its quoted name is looked up in the PROGRAM group of main memory. There is no formal parameter list. The caller and callee exchange data through shared storage.

Save these two lines as `DIST`. The inputs are X and Y. The result in D is the distance from the origin.

```basic
(X²+Y²)^(1÷2)->D
Return
```

Save the caller as a separate program. Both calls use D, so copy the first result to T.

```basic
3->X:4->Y
Prog "DIST"
D->T
5->X:12->Y
Prog "DIST"
D-T◢
```

The two distances are 5 and 13. The difference is 8. X, Y and D retain their values from the last call.

## Return and Stop

Executing `Return` or reaching the end of a called program resumes the caller at its next statement. `Stop` terminates the entire run. `Goto` transfers control within one program and cannot return to the caller.

Calls may nest up to 10 levels deep. Two successive calls to `DIST` use only one level. Calling the caller again with `Prog` adds a level each time and can lead to Nesting ERROR.

## State across nested calls

Suppose P calls Q and Q calls R. On entry to R there are two pending return positions, one in Q and one in P. A `Return` in R resumes Q immediately after its call. Reaching the end of Q then resumes P. A `Stop` in R would discard both continuations. At the outermost level `Return` also ends execution.

Each call preserves a return position, but callers and callees use the same variables. Preserve a caller's value by reserving its variable or copying it to an agreed scratch location. During nested calls the scratch location must remain reserved until the corresponding call returns.

A missing callee causes Go ERROR. A jump in a subroutine also fails if the required label exists only in the caller. Changes to lists made before a failure persist. A procedure intended to be restarted should specify which inputs may be overwritten.
