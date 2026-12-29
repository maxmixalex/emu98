# Programming FAQ

[CASIO Python](python.en.md) » [Frequently asked questions](python-faq.en.md) » Programming FAQ  |  [Previous](python-faq-files.en.md)  |  [Next](python-faq-model.en.md)

## Why does adding 3 to an input of 12 fail?

The result of `input` is text. The expression `"12" + "3"` produces `"123"` while `"12" + 3` raises `TypeError`. Convert with `int` or `float` before adding. Invalid input raises `ValueError`. See [input validation](python-decisions.en.md#section-2).

## Why does changing one cell change an entire column?

The rows of `[[0] * 3] * 2` refer to a single list. Use `[[0] * 3 for i in range(2)]` to create two rows independently. A shallow copy of the outer list still refers to the original rows. See [containers and references](python-03-collections.en.md#section-3).

## Why did sorting leave my variable equal to None?

The method `a.sort()` sorts in place and returns `None`. Writing `a = a.sort()` then binds `a` to that return value. Use `b = sorted(a)` to keep the original. Similar issues arise with `append` and `reverse`.

## Why does a second iteration yield no values?

The functions `sum` and `list` and the statement `for` consume an iterator from its current position. A second traversal starts at the end. Save a list during the first traversal or call the iterator-producing function again.

## Why do default arguments retain values between calls?

Default arguments are evaluated when a function is defined. Appending to a default list changes what later calls see. Use `None` and create the list inside the function for independent results. See [default values](python-08-functions.en.md#section-5).

## Why is a decimal result slightly different from the expected value?

Binary floating point cannot represent every decimal fraction exactly. For quantities with known units and scale, choose an absolute tolerance appropriate to the task and test `abs(a - b) <= tol`. Store quantities with a fixed smallest unit as integers when practical.
