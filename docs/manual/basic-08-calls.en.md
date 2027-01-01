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
