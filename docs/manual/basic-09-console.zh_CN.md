# 文本屏幕与键盘

## 输入与显示

`?→target` 请求输入，前面可以有提示字符串。输入表达式并按 [[key:EXE]] 后，结果存入目标。单独的字符串语句显示一行文字。用 `◢` 可以在显示后暂停。

```basic
"WIDTH"?→W
"HEIGHT"?→H
"AREA"
W×H◢
```

## ClrText 与 Locate

`ClrText` 清空文字屏幕。`Locate column,row,item` 在指定字符格写出字符串或表达式的值。列号从左到右为 1 到 21，行号从上到下为 1 到 7。用较短的文字覆盖较长的文字时，先用空格清除原有字段。

```basic
ClrText
Locate 1,1,"COUNT"
For 9→I To 1 Step -1
Locate 8,1,I
Next
```

## Getkey

`Getkey` 读出当前按键的编号，没有键按下时为 0。长按同一个键会连续读到同一编号。先等待松开原有按键，再等待新的非零值，可以逐次取得按键。

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
K◢
```

标准键盘上 [[key:LEFT]]、[[key:RIGHT]] 和 [[key:EXIT]] 的编号分别是 38、27 和 47。
