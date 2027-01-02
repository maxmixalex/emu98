# 屏幕

`calc.screen` 读取计算器输出的原始画面。皮肤、窗口旋转、配色、暂停提示和缩放算法不会改变读数。比较屏幕时，先判断要比较的是这一帧，还是稍后可能变化的实时画面。

## calc.screen.width

以像素计的列数。当前黑白屏幕有 128 列。最右列的坐标是 `width - 1`。

## calc.screen.height

以像素计的行数。当前黑白屏幕有 64 行。最下行的坐标是 `height - 1`。

## calc.screen.pixel

`calc.screen.pixel(x, y)`

返回整数像素值。原点是左上角，向右为 x 正方向，向下为 y 正方向。坐标必须是屏幕内的整数。越界会引发错误。`mono1-msb` 格式用 1 表示置位，0 表示清除。Lua 中数值 0 也为真，要显式地与 0 或 1 比较。

## calc.screen.hash

`calc.screen.hash()`

返回当前画面原始字节的 SHA-256 十六进制摘要。与参考结果比较时应一并核对宽、高、行跨度和像素格式。光标闪烁也会改变整帧摘要。

## calc.screen.format 和 calc.screen.stride

`format` 是像素格式名，`stride` 是相邻两行起点之间的字节数。当前 `mono1-msb` 每个字节保存八个像素，最高位在左。若只是查询一个点，使用 `pixel` 可以避免依赖存储布局。

## calc.screen.capture

`calc.screen.capture()`

一次性读取画面并返回只读快照。它的 `width`、`height`、`stride`、`format` 和 `data` 保持捕获时的值。`data` 是长度为 `stride * height` 的二进制字符串。快照的 `pixel(x, y)` 和 `hash()` 只访问保存的字节，后续仿真不影响结果。下例核对第一个字节与左上角像素的对应关系。

```lua
local image = calc.screen.capture()
assert(#image.data == image.stride * image.height)
if image.format == "mono1-msb" then
    assert(image.pixel(0, 0) == image.data:byte(1) >> 7)
end
local digest = image.hash()
run(1000)
assert(digest == image.hash())
print(image.width, image.height, image.format, digest)
```
