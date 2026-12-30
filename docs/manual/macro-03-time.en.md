# 3. Time and delays

A duration represents an interval of emulated time in milliseconds or seconds. `WAIT` delays the next operation. `HOLD` keeps the specified keys down for the interval. Both statements use the same duration literals.

## Duration literals

```text
duration ::= digits "ms" | digits ["." fraction] "s"
digits   ::= digit+
fraction ::= digit [digit [digit]]
```

A decimal number is immediately followed by its unit. Milliseconds are integers. Seconds may have one to three fractional digits. Conversion to milliseconds is exact in base ten. For example, `0.1s`, `0.10s`, `0.100s` and `100ms` denote the same interval.

| Duration | Milliseconds | Valid with |
| --- | --- | --- |
| `0ms` | 0 | `WAIT` |
| `0.001s` | 1 | `WAIT`, `HOLD` |
| `2.45s` | 2450 | `WAIT`, `HOLD` |
| `600s` | 600000 | `WAIT`, `HOLD` |

Write a leading zero for a fraction of a second, as in `0.5s`. The forms `.5s`, `5 ms` and `1e3ms` are invalid. A value such as `0.0004s` has too many fractional digits and raises an error before conversion.

## WAIT

`WAIT duration`

Continue after the specified interval of emulated time. The calculator keeps running during the delay and taps already queued can finish. `WAIT 0ms` adds no delay. When changing screens, place the delay after the key that requests the new screen and before the first key that depends on it.

```basic
TAP MENU
WAIT 0.5s
TAP RIGHT
```

This leaves half a second for the main menu to appear. `WAIT` resumes execution when its timer expires, regardless of what is on the LCD. If the cursor key arrives too soon, increase the delay on the second line.

## The emulated clock and the preview

```basic
HOLD RIGHT FOR 300ms
WAIT 0.2s
TAP EXE
```

The first operation sets the origin of the timeline. The preview shows `0`, `300` and `500` in the time column. The player holds [[key:RIGHT]] for the first 300 milliseconds, releases it, waits another 200 milliseconds, then queues [[key:EXE]]. The delay starts at the release.

The preview adds only the durations written in `HOLD` and `WAIT`. Consecutive [`TAP`](macro-02-keys.en.md#tap) statements may share a timestamp. The queue still preserves their order and the calculator takes time to process them during playback.

The clock advances as the calculator executes. Pausing emulation also pauses a pending delay. Increasing the emulation speed shortens the corresponding interval on the host clock while the number of milliseconds in the file stays the same.
