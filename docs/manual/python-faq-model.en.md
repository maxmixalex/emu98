# Calculator, graphics and tools FAQ

<a id="section-1"></a>

## Why does importing turtle or pyplot fail?

Of the three models running 3.50 and 3.71, only the Graph 35+E II supplies these interfaces. Use `from matplotlib import pyplot`. On the fx-9750GIII and fx-9860GIII, draw pixels with `casioplot` as in [mapping coordinates](python-transform.en.md).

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

The first result is black, `(0, 0, 0)`. The second is `None` because row 64 is just outside the buffer. A successful display contains a horizontal mark nine pixels wide near the center. Check this small drawing before applying a coordinate transformation to a full data series.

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

<a id="section-4"></a>

## Why does a type-checked program raise ImportError?

A `.pyi` stub describes an interface. Check whether the ROM supplies it or a matching `.py` implementation is available for transfer. The `typing` declarations support analysis only. These ROMs do not supply that module. See [static typing](python-16-types.en.md).

If `scale.pyi` declares `convert` but `scale.py` is missing, the editor can still show the declaration. On the calculator, try `import scale` before testing `scale.convert(3, 2)`. A successful import followed by `AttributeError` means the module loaded without that member. Compare the deployed implementation with the declaration.

<a id="section-5"></a>

## Why was a breakpoint skipped?

Check the entry script and the module actually imported. Move the breakpoint to an assignment that is certain to execute. Blank lines and comments contain no executable instructions. A function body runs when called. After editing a dependency, end the session and resend the project from its entry.

For a function called inside `if count:`, place the first breakpoint on the test and the second on an executable line in the body. A zero count explains a stop at the first location alone. If neither breakpoint is reached, confirm that the entry is the caller and check for a preceding exception. F11 at the call steps into the selected function, whereas F10 normally resumes at the next line in the caller.
