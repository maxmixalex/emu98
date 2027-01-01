# 屏幕

## calc.screen.width

屏幕的列数，黑白液晶为 128。

## calc.screen.height

屏幕的行数，黑白液晶为 64。

## calc.screen.pixel

`calc.screen.pixel(x, y)`

读取一个像素，点亮时返回 `true`，熄灭时返回 `false`。整数坐标从左上角 `(0, 0)` 起向右、向下递增。最大坐标是 `(127, 63)`。坐标越界会引发错误。

```lua
local s = calc.screen
print(s.pixel(s.width - 1, s.height - 1))
```

## calc.screen.hash

`calc.screen.hash()`

返回当前可见液晶位图的 SHA-256 十六进制摘要。输入为逐行排列的 1024 字节，每行 16 字节，最高位对应最左侧像素。桌面缩放、皮肤和液晶配色不参与计算。

```lua
local digest = calc.screen.hash()
assert(#digest == 64)
print(digest)
```
