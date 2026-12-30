# 2. Literals and units

## Duration literals

```text
duration ::= digits "ms" | digits ["." fraction] "s"
digits   ::= digit+
fraction ::= digit [digit [digit]]
```

`digit` stands for an ASCII digit from 0 to 9. No whitespace separates the number and unit. Milliseconds require an integer. Seconds allow one to three decimal places. `0.1s`, `0.10s`, `0.100s` and `100ms` all denote the same integer number of milliseconds. Include the leading zero for times below one second.

`WAIT` accepts 0 through 600000 milliseconds. `HOLD` accepts 1 through 600000. The forms `.5s`, `5 ms`, `0.0004s` and `1e3ms` cause syntax errors. Excess decimal places are never rounded away.

## Cycle counts, addresses and byte strings

In `RUN 1000` the count is decimal. Addresses and values in assertions are hexadecimal without a `0x` prefix. Each memory byte needs two digits. For example `010A` specifies 01 at the given address and 0A at the next address.

## Series values

`"G"`, `"GII"` and `"GIII"` are the three possible values of [Calc.Rom.Series](macro-04-branches.en.md). The double quotes are part of the syntax.
