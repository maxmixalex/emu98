# Frequently asked questions

<a id="section-1"></a>

## Identify the failing operation

Use a one-line script such as `print(6 * 7)` to check the path from the selected file to visible output. If it prints 42, restore the original entry file and check the next operation in isolation. The point at which behavior first differs from the expected result determines the next test.

| Observation | Smallest useful check | Interpretation |
| --- | --- | --- |
| The entry runs but a module fails | Run `import arith` in a fresh shell in the same directory | An error inside the module can identify another missing dependency |
| The first test works but the second differs | Call the function twice with the same input | Check mutated arguments, saved defaults and globals |
| A curve is missing | Read one known coordinate before display | `None` identifies an invalid point, white identifies an unwritten or erased point |
| A number looks right but fails a test | Print `type(x)`, `repr(x)` and the difference after conversion | Check text conversion and rounding separately |

For a failure that depends on input order, retain the smallest sequence that reproduces it. An empty sequence, a single item and two identical items distinguish many boundary cases. When an exception occurs, use the last file and line in the report to find the operation, then trace its arguments back to the input.

<a id="section-2"></a>

## Where to start

If a file is missing or cannot be opened, check its format first. If a script opens but fails when run, note the final exception type and confirm which file ran. For incorrect results without an exception, reduce the input and inspect the operands of the expression.

- [Files and execution FAQ](python-faq-files.en.md)
  - [Why does a stored file not appear in PYTHON?](python-faq-files.en.md#section-1)
  - [Why does RUN work when OPEN reports Invalid Data Size?](python-faq-files.en.md#section-2)
  - [Why does indentation fail after a transfer?](python-faq-files.en.md#section-3)
  - [Why does an edited module still return the old result?](python-faq-files.en.md#section-4)
  - [Why do function definitions produce no output?](python-faq-files.en.md#section-5)

- [Programming FAQ](python-faq-code.en.md)
  - [Why does adding 3 to an input of 12 fail?](python-faq-code.en.md#section-1)
  - [Why does changing one cell change an entire column?](python-faq-code.en.md#section-2)
  - [Why did sorting leave my variable equal to None?](python-faq-code.en.md#section-3)
  - [Why does a second iteration yield no values?](python-faq-code.en.md#section-4)
  - [Why do default arguments retain values between calls?](python-faq-code.en.md#section-5)
  - [Why is a decimal result slightly different from the expected value?](python-faq-code.en.md#section-6)

- [Calculator, graphics and tools FAQ](python-faq-model.en.md)
  - [Why does importing turtle or pyplot fail?](python-faq-model.en.md#section-1)
  - [Why is nothing visible after set_pixel?](python-faq-model.en.md#section-2)
  - [Why does reversal work on a list but fail on a string?](python-faq-model.en.md#section-3)
  - [Why does a type-checked program raise ImportError?](python-faq-model.en.md#section-4)
  - [Why was a breakpoint skipped?](python-faq-model.en.md#section-5)
