# Calculator, graphics and tools FAQ

<a id="section-1"></a>

## Why does importing turtle or pyplot fail?

An `ImportError` indicates that the requested module or name could not be imported. The [[model:Graph 35+E II]] provides both modules. Check [Available modules](python-versions.en.md#section-1) to see whether the calculator provides these extensions. Import `pyplot` with `from matplotlib import pyplot`. For points and lines, [`casioplot`](python-transform.en.md) is an alternative.

Importing a module and selecting a local alias are separate steps. After `from matplotlib import pyplot as plt`, calls begin with `plt.`. A later `pyplot.show()` fails with `NameError` even if the import succeeded. A failure on the import line itself indicates a different problem. Check the loaded model before changing the member name.

<a id="section-2"></a>

## Why is nothing visible after set_pixel?

The call updates a buffer. Check for a subsequent `show_screen` and any intervening `clear_screen`. Read the point back with `get_pixel`. A result of `None` suggests checking the coordinates first. A white point on a white background is invisible too.

```python
import casioplot as cp

cp.clear_screen()
for x in range(60, 69):
    cp.set_pixel(x, 32)
print(cp.get_pixel(64, 32))
print(cp.get_pixel(64, 64))
cp.show_screen()
```

The first read picks up a black point `(0, 0, 0)` on the nine-pixel horizontal line near the center. The second returns `None` because the bottom row has coordinate 63. Since `get_pixel` reads the drawing buffer, both calls see the new drawing even though the two `print` statements come before `show_screen`.

<a id="section-3"></a>

## Why does reversal work on a list but fail on a string?

Only some sequence types support non-unit slice steps on the listed versions. The expression `"".join(list(text)[::-1])` constructs a list and rejoins its characters in reverse. It allocates several objects. To process one character at a time, generate indices with `range(len(text)-1, -1, -1)`.

```python
text = "CASIO"
for i in range(len(text) - 1, -1, -1):
    print(text[i], end="")
print()
```

This prints `OISAC`. The excluded stop of −1 lets the traversal reach index 0. For the empty string the starting index is already −1, so the loop performs no indexing and the final call prints only a newline.

To compare text with its reversal, work inward from both ends. In a string of odd length the middle character always equals itself and can be skipped. The loop needs just one index even for a long string.

```python
def palindrome(s):
    for i in range(len(s) // 2):
        if s[i] != s[-1-i]:
            return False
    return True

print(palindrome("LEVEL"), palindrome("LEVER"))
```

<a id="section-4"></a>

## Why does a type-checked program raise ImportError?

A `.pyi` stub describes an interface. Check whether the ROM supplies it or a matching `.py` implementation is available for transfer. The `typing` declarations support analysis only. These ROMs do not supply that module. See [static typing](python-16-types.en.md).

If `scale.pyi` declares `convert`, the editor can display the name even when `scale.py` is missing. If `import scale` succeeds and evaluating `scale.convert` raises `AttributeError`, an executable module is present but lacks the attribute. The stub on the computer and the program in storage memory often come from different revisions.

<a id="section-5"></a>

## Why was a breakpoint skipped?

Check the entry script and the module actually imported. Move the breakpoint to an assignment that is certain to execute. Blank lines and comments contain no executable instructions. A function body runs when called. After editing a dependency, end the session and resend the project from its entry.

For a function called inside `if count:`, place the first breakpoint on the test and the second on an executable line in the body. A zero count explains a stop at the first location alone. If neither breakpoint is reached, confirm that the entry is the caller and check for a preceding exception. F11 at the call steps into the selected function, whereas F10 normally resumes at the next line in the caller.
