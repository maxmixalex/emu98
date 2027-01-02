# Screen

`calc.screen` observes raw calculator output. Window rotation, skins, colors, pause messages and scaling have no effect. Choose a live reading or a saved frame before comparing images.

## calc.screen.width

Column count in pixels, 128 on current monochrome displays. The last column is `width - 1`.

## calc.screen.height

Row count in pixels, 64 on current monochrome displays. The last row is `height - 1`.

## calc.screen.pixel

`calc.screen.pixel(x, y)`

Return an integer sample. Coordinates increase rightwards and downwards from the upper left. An out-of-range or nonintegral coordinate raises an error. With `mono1-msb`, 1 denotes a set bit and 0 a clear bit. Test the value explicitly because zero is true in Lua.

## calc.screen.hash

`calc.screen.hash()`

Return the hexadecimal SHA-256 digest of the raw frame bytes. Compare the dimensions, stride and pixel format alongside the digest. Even a blinking cursor changes the whole-frame digest.

## calc.screen.format and calc.screen.stride

`format` names the encoding. `stride` is the distance in bytes between successive row starts. In `mono1-msb` a byte packs eight pixels, leftmost in the high bit. Use `pixel` for a layout-independent sample.

## calc.screen.capture

`calc.screen.capture()`

Capture one frame and return a read-only snapshot. Its `width`, `height`, `stride`, `format` and `data` retain their original values. The binary string `data` contains `stride * height` bytes. The snapshot functions `pixel(x, y)` and `hash()` observe that frame even after execution advances. Here is how to check the top-left sample against the first byte.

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
