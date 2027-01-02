# 键盘

脚本与皮肤共用计算器的物理键名。电脑快捷键可以重映射，脚本里的键名不受映射影响。跨机型执行时，优先查询脚本真正需要的键。

## calc.keyboard.keys

`calc.keyboard.keys()`

返回从 1 开始的字符串数组，每个元素代表一个物理键。修改这个数组不改变计算器。顺序只适合遍历，请勿用数组下标标识某个键。

## calc.keyboard.hasKey

`calc.keyboard.hasKey(name)`

如果当前机型具有指定的物理键，返回 `true`。未知键返回 `false`。某些机型可以用 `tap` 输入字母，字母对应的组合输入不会因此成为物理键。

## calc.keyboard.tapCycles

`calc.keyboard.tapCycles(name)`

返回 `tap` 对该输入请求的整数周期数，包含按下和松开的扫描时间。未知输入会引发错误。查询不产生按键事件，也不推进仿真。

```lua
local kb = calc.keyboard
for _, name in ipairs(kb.keys()) do
    assert(kb.hasKey(name))
    print(name, kb.tapCycles(name))
end
```
