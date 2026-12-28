# 11. String operations

```text
string_var ::= "Str" number
string     ::= '"' character* '"' | string_var | string_function
```

`Str 1` through `Str 20` are independent string memories. Double quotes delimit literals. Starting at character 2, this example takes three characters (BCD) and appends an exclamation mark.

```basic
"ABCDE"→Str 1
StrMid(Str 1,2,3)+"!"→Str 2
Str 2◢
```

## String functions

Here s and t denote strings, i is a one-based position and n counts characters.

| Function | Result |
| --- | --- |
| `StrJoin(s,t)` or `s+t` | Concatenate s and t |
| `StrLen(s)` | Length |
| `StrLeft(s,n)` or `StrRight(s,n)` | First or last n characters |
| `StrMid(s,i,n)` | n characters starting at i |
| `StrSrc(s,t)` | First matching position, 0 if missing |
| `StrCmp(s,t)` | 0 for equal strings |
| `StrUpr(s)` or `StrLwr(s)` | Uppercase or lowercase |
| `StrInv(s)` | Reverse character order |

## StrSrc

`StrSrc(text,part)`　`StrSrc(text,part,start)`

Search from start, defaulting to 1. The result is relative to the original beginning even when the search starts later. A miss returns zero. Test it before slicing.

```basic
"AB-AB"→Str 1
StrSrc(Str 1,"AB",2)→P
If P>0
Then
StrMid(Str 1,P)→Str 2
Str 2◢
IfEnd
```

P is 4. Omitting the length in StrMid takes the suffix starting at P. The result is AB and Str 1 is unchanged.

## StrJoin

`StrJoin(a,b)` and `a+b` return a new string in operand order. String positions count calculator characters. Debugger file offsets count encoded bytes. Keep the two units separate.

[Table of contents](basic.en.md)　[‹ Lists and matrices](basic-10-arrays.en.md)　[Graphics and coordinate systems ›](basic-12-graphics.en.md)
