# Strings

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

[Contents](basic.en.md)　[‹ Lists and matrices](basic-09-arrays.en.md)　[Drawing and pixels ›](basic-11-graphics.en.md)
