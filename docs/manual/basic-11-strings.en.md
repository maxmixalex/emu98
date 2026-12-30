# 11. String operations

Double quotes delimit a string literal. `Str 1` through `Str 20` are separate string memories. Assigning one to another leaves two values that can be changed independently.

## String functions

Positions count calculator characters starting at 1. A function or command token in a string counts as one character even when its displayed name has several letters. Consequently `StrLen` can differ from the number of bytes used in a program file.

| Expression | Result |
| --- | --- |
| `StrLen("A-107")` | 5 |
| `StrLeft("A-107",2)` | `"A-"` |
| `StrRight("A-107",3)` | `"107"` |
| `StrMid("A-107",3)` | `"107"` |
| `StrInv("A-107")` | `"701-A"` |

`StrLeft(s,n)` and `StrRight(s,n)` take `n` characters from the respective ends. `StrMid(s,i,n)` extracts a substring starting at position `i`. Omitting the last argument extends it to the end. Another way to read a fixed-width field is to take the suffix at the starting position and limit its width with `StrLeft`.

```basic
"2026-12-30"→Str 1
StrLeft(StrMid(Str 1,6),2)→Str 2
Str 2◢
```

Position 6 is the first digit of the month. The inner call returns `"12-30"` and the outer call takes `"12"`. `Str 1` keeps the original date.

## StrSrc

```text
StrSrc(text,part[,start])
```

Search `text` for `part` starting at `start`, or at position 1 if omitted. Return the original position of the first match, or 0 if absent. To search again, move the starting position past the previous match.

```basic
"A:17:OK"→Str 1
StrSrc(Str 1,":")→P
If P>0
Then StrSrc(Str 1,":",P+1)→Q
If Q>P+1
Then StrLeft(StrMid(Str 1,P+1),Q-P-1)→Str 2
Str 2◢
IfEnd
IfEnd
```

The separators occur at 2 and 5. The field starts at `P+1` and has length `Q-P-1`, so the output is `17`. The second test covers both a missing second separator and an empty field.

## StrJoin

`StrJoin(a,b)` and `a+b` concatenate two strings in left-to-right order. With two string operands, `"12"+"3"` therefore gives `"123"`. Assign the combined string to a string memory to keep it.

```basic
"READY"→Str 1
StrJoin("STATUS: ",Str 1)→Str 2
Str 2◢
```

## StrCmp, StrUpr and StrLwr

`StrCmp(a,b)` compares strings using calculator character codes. The result is 0 for equality, −1 when `a` precedes `b`, and 1 when it follows. Test equality with `StrCmp(a,b)=0`.

`StrUpr(s)` and `StrLwr(s)` return upper- and lower-case forms. For a case-insensitive comparison convert both operands to the same case. For instance, `StrCmp(StrUpr(Str 1),"YES")=0` accepts `"yes"`, `"Yes"` or `"YES"`.

## StrRotate and StrShift

`StrRotate(s,n)` wraps the displaced characters around to the other end. `StrShift(s,n)` discards them. A positive count moves left and a negative count moves right. Omitting `n` moves one place to the left.

| Expression | Result |
| --- | --- |
| `StrRotate("ABCDE",2)` | `"CDEAB"` |
| `StrRotate("ABCDE",-1)` | `"EABCD"` |
| `StrShift("ABCDE",2)` | `"CDE"` |
| `StrShift("ABCDE",-1)` | `"ABCD"` |

## Exp

`Exp(s)` evaluates a string as an expression. `Exp("12+3")` gives the number 15, whereas `"12+3"` alone contains four characters. Variables use their values at the time of the call. The string must contain expression tokens that the calculator recognizes.
