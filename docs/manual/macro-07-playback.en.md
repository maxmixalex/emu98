# Recording, preview and playback

## Generating source from key presses

Prepare the screen from which playback will start and begin recording a keyboard macro. Stop and save when finished. Timing begins at the first key event. Each change to the set of pressed keys starts a new interval of emulated time.

```basic
HOLD UP FOR 30ms
HOLD UP, RIGHT FOR 120ms
HOLD RIGHT FOR 40ms
WAIT 100ms
TAP EXE
```

Here the up key goes down first and the right key follows 30 milliseconds later. Both are down for 120 milliseconds, then the right key remains alone. Another 100 milliseconds elapse after release before the tap on [[key:EXE]].

## Preview

![Keyboard macro preview](images/macro.en.png)

The preview follows source structure and omits blank lines. Preferences lets you display the key images of the current skin. The time column accumulates scheduled `WAIT` and `HOLD` intervals. Adjacent taps can show the same time while retaining the order of presses and releases.

## Stopping playback

The upper-right corner of the window shows the current operation during playback. Stopping cancels pending input and releases held keys. Completed operations on the calculator remain in effect.

> [!WARNING]
> The built-in OS ERROR macro requires a cold start and discards volatile RAM. Factory tests and resets may erase data. Save the state before running these macros.
