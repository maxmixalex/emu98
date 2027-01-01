# Screen

## calc.screen.width

Number of display columns, 128 on the monochrome LCD.

## calc.screen.height

Number of display rows, 64 on the monochrome LCD.

## calc.screen.pixel

`calc.screen.pixel(x, y)`

Read one pixel. Returns `true` for a set pixel and `false` for a clear one. Integer coordinates increase rightwards and downwards from `(0, 0)` at the top left. The last pixel is `(127, 63)`. Out-of-range coordinates raise an error.

```lua
local s = calc.screen
print(s.pixel(s.width - 1, s.height - 1))
```

## calc.screen.hash

`calc.screen.hash()`

Return the SHA-256 digest of the visible LCD bitmap as a hexadecimal string. The input consists of 1,024 bytes in row order, 16 bytes per row, most significant bit at the left. Desktop scaling, skin and LCD colors have no effect.

```lua
local digest = calc.screen.hash()
assert(#digest == 64)
print(digest)
```
