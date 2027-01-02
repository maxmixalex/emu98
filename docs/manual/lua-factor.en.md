# 3. Turning actions into functions

A recording preserves the timing of one interaction. Making the parts that vary into parameters lets you reuse the interaction. The following example evaluates two sums on the ordinary arithmetic input line.

## Enter a number

```lua
local function digits(n)
    assert(math.type(n) == "integer" and n >= 0)
    for key in tostring(n):gmatch("%d") do
        tap(key)
    end
end

local function add(a, b)
    tap "AC/ON"
    digits(a)
    tap "+"
    digits(b)
    tap "EXE"
    wait(duration.ms(500))
    print(a, b, calc.screen.hash())
end

add(12, 30)
add(43, 7)
```

`digits` sends the decimal representation of a nonnegative integer one character at a time. `add` handles a complete expression, starting by clearing the previous line. The answers are 42 and 50. In the script window compare the digests for the same inputs across runs.

## Wait for a condition

Drawing time depends on the expression and the machine. Set a deadline when polling a condition. The next example clears a nonempty arithmetic input line, checks at most 20 times and returns on the first change.

```lua
local function changed(old)
    for i = 1, 20 do
        local current = calc.screen.hash()
        if current ~= old then return i end
        wait(duration.ms(50))
    end
    error("display did not change")
end

local old = calc.screen.hash()
tap "AC/ON"
print(changed(old))
```

Advance emulation with `wait` or `run` after an unsuccessful check. A Lua busy loop would only consume the instruction budget. To wait for a particular image, test for equality with a reference digest instead.
