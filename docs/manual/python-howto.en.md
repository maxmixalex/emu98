# Topic guides

Some calculations call the same function many times. Others have only one chance to read each observation. These guides cover bracketing a zero, estimating variance as readings arrive, choosing a sampling position for each screen column and processing long sequences in limited memory. The [library reference](python-library.en.md) describes individual functions and their results.

- [Finding a real root by bisection](python-roots.en.md)
  - [Bracket the root](python-roots.en.md#section-1)
  - [Implementation](python-roots.en.md#section-2)
  - [Interpret the stopping test](python-roots.en.md#section-3)

- [Computing a running mean and variance](python-sample.en.md)
  - [Choosing the state](python-sample.en.md#section-1)
  - [Combining two samples](python-sample.en.md#section-2)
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

| Required result | State between iterations | Limits on accuracy or storage |
| --- | --- | --- |
| One zero of a continuous function | Endpoints and the value at the left endpoint | Half the interval width and spacing of representable values |
| Variance of all readings | Count, mean and sum of squared deviations | Precision of the readings and rounding in the subtractions |
| Function value in each column | Column number and coordinate limits | Spacing of samples and the height represented by a row |
| Mean of recent readings | Circular buffer, running total and index | Window width and accumulated rounding in the total |

A running mean over the entire sample needs no old readings. A moving mean must subtract the value leaving the window, so it must retain at least enough history to recover that value. Similarly, a plot with predetermined limits can consume a stream once. A plot whose limits depend on the largest and smallest observations requires another pass over the data or a stored copy.

When a measured period decreases gradually, the mean of the complete sample describes the entire observation while the mean of the last three readings follows the current period more closely. For `[8, 6, 4, 2]` the overall mean is 5 and the two moving means are 6 and 4. To plot the latter, choose either the center or the end of the window as the horizontal coordinate. The center represents the time of the observations and the end represents the time when the result became available.
