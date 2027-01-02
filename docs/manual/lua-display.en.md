# Compare part of the display

A whole-screen digest includes the status line and cursor. To check a drawing, record only a rectangle inside it. Run from the same starting state on both occasions and compare the output row by row.

## Fix the sample area

Open a static graph on the calculator and save its state. This program takes a rectangle 32 pixels wide and 12 pixels high, starting eight pixels right and eight pixels down from the upper left corner. A set pixel prints as `#` and a clear pixel as `.`.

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

This checks stability across two observations. To check a particular drawing, verify the output on a reference machine and replace the initializer for `expected` with a Lua long string containing its twelve lines. Keep the line breaks between rows and omit the final newline.

## Locate a difference

Divide the rectangle in half and print the two halves separately to locate differing pixels. For a displaced drawing, compare view windows and axis settings. For a small, fixed area of differences, look for a cursor or prompt inside the sampled region.
