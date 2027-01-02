# 7. Naming a sample

A sheet of measurements often has a batch identifier above each group. The two leading zeros in batch `"007"` matter, though they would disappear in an arithmetic calculation. Enclosing the characters in double quotes makes a string.

## Building a label

```basic
"A-007"->Str 1
StrRight(Str 1,3)->Str 2
StrJoin("LOT ",Str 2)->Str 3
Str 3◢
StrLen(Str 2)◢
```

`Str 1` is the first string memory. `StrRight` takes the last three characters without changing the identifier. `StrJoin` places two strings end to end, including the space at the end of the first one. The display shows `LOT 007` followed by the length 3.

Change the identifier to `"B-42"` and the last three characters will be `"-42"`. A variable-length identifier calls for a different rule. Look for the separator first.

## Splitting at a position

```basic
"B-42"->Str 1
StrSrc(Str 1,"-")->P
If P>0 And P<StrLen(Str 1)
Then StrMid(Str 1,P+1)->Str 2
Str 2◢
Else "CHECK ID"◢
IfEnd
```

The hyphen is character 2, so P is 2. The identifier starts one position later. Omitting the length takes all the remaining characters. `StrSrc` returns zero for a missing separator. The second comparison also rejects `"B-"`, which has a separator but no identifier.

String memories and these functions are in the GII and GIII string command tables. On version 1.11 a fixed batch label can be displayed directly in quotes.
