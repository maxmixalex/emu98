# Topic guides

Each guide states the conditions for a method, gives a complete program and explains how to check the result. See the [library reference](python-library.en.md) for individual function signatures.

- [Finding a real root by bisection](python-roots.en.md)
  - [Bracket the root](python-roots.en.md#section-1)
  - [Implementation](python-roots.en.md#section-2)
  - [Interpret the stopping test](python-roots.en.md#section-3)

- [Computing a running mean and variance](python-sample.en.md)
  - [Choosing the state](python-sample.en.md#section-1)
  - [Checking the program](python-sample.en.md#section-2)
  - [Consuming one-shot input](python-sample.en.md#section-3)

- [Mapping a function to pixels](python-transform.en.md)
  - [Endpoints and origin](python-transform.en.md#section-1)
  - [Draw one period](python-transform.en.md#section-2)
  - [Clipping and sampling](python-transform.en.md#section-3)

- [Reducing peak memory](python-memory.en.md)
  - [Separate storage from working memory](python-memory.en.md#section-1)
  - [Produce values on demand](python-memory.en.md#section-2)
  - [Keep a fixed-size window](python-memory.en.md#section-3)
  - [Locate allocation peaks](python-memory.en.md#section-4)

<a id="section-1"></a>

## Choosing a method

A measurement program often needs both a numerical result and a display. Decide which information has to survive each iteration before choosing a data structure. The following tasks require different kinds of state.

| Required result | State retained during the calculation | Check |
| --- | --- | --- |
| A zero of a continuous function | Two endpoints and the sign at the left endpoint | Opposite signs until the interval is narrow enough |
| Variance of all readings so far | Count, mean and sum of squared deviations | A constant input gives zero variance |
| One function value per column | Column index and coordinate bounds | The two extreme columns represent the specified endpoints |
| Mean of the latest readings | Fixed-size buffer, running total and replacement position | A full window gives the same mean as direct summation |

A running mean over the entire sample needs no old readings. A moving mean must subtract the value leaving the window, so it must retain at least enough history to recover that value. Similarly, a plot with predetermined limits can consume a stream once. A plot whose limits depend on the largest and smallest observations requires another pass over the data or a stored copy.

For a small test case, use a second calculation whose intermediate results can be checked by hand. For example, the three consecutive means of width two for `[2, 4, 6, 8]` are 3, 5 and 7. A running mean over all four values is 5. These different answers help identify which calculation a program is actually performing.
