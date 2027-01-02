# 比较屏幕的一部分

整屏摘要会受到状态栏和光标的影响。要检查图形是否正确绘制，可以只记录图形内部的矩形。在同一份初始状态下运行两次，逐行比较结果。

## 固定取样范围

在计算器上打开一幅静止图形，保存状态。下面的脚本从左上角向右、向下各移动 8 个像素，输出一个宽 32、高 12 像素的矩形。`#` 表示点亮的像素，`.` 表示其余像素。

```lua
local function region(x, y, w, h)
    local screen = calc.screen.capture()
    assert(x >= 0 and x + w <= screen.width)
    assert(y >= 0 and y + h <= screen.height)
    local rows = {}
    for j = y, y + h - 1 do
        local row = {}
        for i = x, x + w - 1 do
            row[#row + 1] = screen.pixel(i, j) == 1 and "#" or "."
        end
        rows[#rows + 1] = table.concat(row)
    end
    return table.concat(rows, "\n")
end

local expected = region(8, 8, 32, 12)
print(expected)
wait(duration.ms(250))
assert(region(8, 8, 32, 12) == expected, "region changed")
```

这项检查只要求两次观察相同。在参考机上核对输出无误后，把 `expected` 的初值换成包含 12 行输出的 Lua 长字符串，即可和固定图案比较。长字符串中应保留行与行之间的换行，最后一行末尾不留换行。

## 定位差异

把取样矩形分成左右两半，分别打印，直到找到不同的像素。如果两次测试的图形整体偏移，先核对图形视窗和坐标轴设置。若差异局限于固定的一小块区域，检查是否有光标或提示符进入该区域。
