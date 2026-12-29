# Calculator, graphics and tools FAQ

[CASIO Python](python.en.md) » [Frequently asked questions](python-faq.en.md) » Calculator, graphics and tools FAQ  |  [Previous](python-faq-code.en.md)  |  [Next](python-modules.en.md)

## Why does importing turtle or pyplot fail?

Of the three models running 3.50 and 3.71, only the Graph 35+E II supplies these interfaces. Use `from matplotlib import pyplot`. On the fx-9750GIII and fx-9860GIII, draw pixels with `casioplot` as in [mapping coordinates](python-transform.en.md).

## Why is nothing visible after set_pixel?

The call updates a buffer. Check for a subsequent `show_screen` and any intervening `clear_screen`. Read the point back with `get_pixel`. A result of `None` suggests checking the coordinates first. A white point on a white background is invisible too.

## Why does reversal work on a list but fail on a string?

Only some sequence types support non-unit slice steps on the listed versions. The expression `"".join(list(text)[::-1])` constructs a list and rejoins its characters in reverse. It allocates several objects. To process one character at a time, generate indices with `range(len(text)-1, -1, -1)`.

## Why does a type-checked program raise ImportError?

A `.pyi` stub describes an interface. Check whether the ROM supplies it or a matching `.py` implementation is available for transfer. The `typing` declarations support analysis only. These ROMs do not supply that module. See [static typing](python-16-types.en.md).

## Why was a breakpoint skipped?

Check the entry script and the module actually imported. Move the breakpoint to an assignment that is certain to execute. Blank lines and comments contain no executable instructions. A function body runs when called. After editing a dependency, end the session and resend the project from its entry.
