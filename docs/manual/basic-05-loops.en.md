# Loops and exits

## For … To … Step … Next

`For start→I To end Step step` initializes I. Next adds the step and checks whether I passed the bound. Step defaults to 1. Use a negative value for a descending loop. Avoid a zero step or changing I in the body.

```basic
0→S
For 10→I To 2 Step -2
S+I→S
Next
S◢
```

I takes the values 10, 8, 6, 4 and 2. The sequence includes the exact endpoint, producing 30.

## Conditional loops

| Start | End | First test |
| --- | --- | --- |
| `While A<3` | `WhileEnd` | Before entry, possibly zero iterations |
| `Do` | `LpWhile A>0` | After entry, at least one iteration |

```basic
0→A
While A<3
A+1→A
WhileEnd
Do
A-1→A
LpWhile A>0
A◢
```

The first loop increases A to 3. The second reduces it to 0. Both repeat while the test holds.

## Break

Leave the innermost For, While or Do. Execution resumes after its closing command. Use [Stop](basic-07-calls.en.md) to terminate the run.

[Contents](basic.en.md)　[‹ Tests and branches](basic-04-tests.en.md)　[Labels and menus ›](basic-06-labels.en.md)
