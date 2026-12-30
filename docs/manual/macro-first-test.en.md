# 3. Checking calculator state

## Starting from a known state

Keyboard macros operate the current calculator. To check registers or memory after a few steps, add an assertion to the same e98 BASIC source. Emu98 makes an isolated copy of the current state and starts at the first line in that copy. Even keys preceding the assertion go only to the copy.

Pause the calculator and inspect the program counter PC in the debugger. Suppose it reads `A0000000`. Write the following line, substituting the value you actually observed on the right.

```basic
ASSERT REG PC = A0000000
```

The comparison takes place before any instruction runs in the copy. A mismatch reports the source line, expected value and actual value. Restore the same starting state to repeat the check.

## Running between checks

```basic
ASSERT REG PC = A0000000
RUN 8
ASSERT MEM 88001000 = 12345678
```

This example assumes a program that writes the four bytes `12 34 56 78` to the specified location within eight cycles. The expected result depends on the program and starting state. Write the cycle count in decimal and the address and expected values in hexadecimal.
