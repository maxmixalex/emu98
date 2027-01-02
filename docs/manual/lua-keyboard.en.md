# Keyboard

Scripts address physical keys independently of the PC shortcut layout. For portable scripts, test for the key the task requires.

## calc.keyboard.keys

`calc.keyboard.keys()`

Return a fresh one-based list of physical key names. Mutating this array has no effect on the device. Use names rather than positions to identify keys.

## calc.keyboard.hasKey

`calc.keyboard.hasKey(name)`

Return true for a physical key on this model and false for an unknown name. Alphabetic sequences recognized by `tap` need not correspond to individual physical keys.

## calc.keyboard.tapCycles

`calc.keyboard.tapCycles(name)`

Return the integer cycle count requested by `tap`, including press and release scans. Unknown inputs raise an error. The query sends no input and advances no time.

```lua
local kb = calc.keyboard
for _, name in ipairs(kb.keys()) do
    assert(kb.hasKey(name))
    print(name, kb.tapCycles(name))
end
```
