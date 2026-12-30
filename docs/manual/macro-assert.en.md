# Assertions

On reaching `ASSERT`, Emu98 compares the current state of the copy with the expected value on the right. Comparison does not advance the clock. Use hexadecimal digits in either case.

## ASSERT REG

`ASSERT REG register = value` compares one register with a value of 1 to 8 hexadecimal digits. Available registers are `R0` through `R15`, `PC`, `PR`, `SR`, `GBR`, `VBR`, `SPC`, `SSR`, `MACH` and `MACL`.

```basic
ASSERT REG R0 = F
ASSERT REG R0 = 0000000F
```

Both lines require R0 to contain decimal 15.

## ASSERT MEM

`ASSERT MEM address = bytes` compares consecutive bytes in increasing address order. The starting address takes 1 to 8 digits. Each pair on the right denotes one byte with no intervening spaces.

```basic
ASSERT MEM 88000000 = 1234
ASSERT MEM 88000001 = 34
```

The first assertion checks two addresses. The second checks only the later byte.

## ASSERT LCD

`ASSERT LCD = digest` compares the SHA-256 digest of the LCD using 64 consecutive hexadecimal digits. To establish an expected value, run from known input to the point of interest and use zeros for a temporary comparison. Verify the screen before copying the reported digest into the program.

```basic
ASSERT LCD = 0000000000000000000000000000000000000000000000000000000000000000
```

The zeros are a placeholder. This example reports a mismatch. Even a blank display has its own digest.
