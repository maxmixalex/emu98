# String functions

## Length and substrings

`Str 1` through `Str 20` store separate strings. `StrLen(s)` counts calculator characters. A command token counts once even if it displays several letters. `StrLeft(s,n)` and `StrRight(s,n)` take n characters from the left or right end. `StrMid(s,p)` takes the suffix starting at position p, counting from 1.

```basic
"AB-123"→Str 1
StrLeft(Str 1,2)◢
StrMid(Str 1,4)◢
```

The results are `AB` and `123`. Both calls leave the original string intact.

## Searching and joining

`StrSrc(s,part[,start])` looks for part from start, which defaults to 1. It returns the first matching position in the original string, or 0 on failure. `StrJoin(a,b)` appends b to a.

```basic
"SPEED:18"→Str 1
StrSrc(Str 1,":")→P
If P>0 And P<StrLen(Str 1)
Then StrMid(Str 1,P+1)→Str 2
StrJoin(Str 2," KM/H")◢
IfEnd
```

The colon occupies position 6. Extracting the following characters and adding the unit gives `18 KM/H`. To evaluate the numeric text as an expression use `Exp(Str 2)`. Variables take their values at the time of the call.

## Comparison and transformation

`StrCmp(a,b)` compares character codes. It returns −1, 0 or 1 when a precedes, equals or follows b. `StrUpr` and `StrLwr` convert letters to upper and lower case. For example `StrCmp(StrUpr(Str 1),"YES")=0` also matches `Yes`.

`StrRotate(s,n)` wraps displaced characters around to the opposite end. `StrShift(s,n)` discards them. Positive counts move left and negative counts move right. The default is one place to the left.

```basic
StrRotate("ABCD",1)◢
StrShift("ABCD",-1)◢
```

The outputs are `BCDA` and `ABC`.
