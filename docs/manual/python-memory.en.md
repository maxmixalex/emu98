# Reducing peak memory

<a id="section-1"></a>

## Separate storage from working memory

Storage memory holds the source. At runtime the interpreter also allocates compiled code, frames, containers and strings. A file can fit in storage while its simultaneous intermediate results exceed working memory. For `MemoryError`, locate the failed allocation.

<a id="section-2"></a>

## Produce values on demand

```python
def sumsq(n):
    return sum(i * i for i in range(n))

print(sumsq(10))  # 285
```

Building `[i*i for i in range(n)]` keeps the full list during summation. A generator supplies terms individually, avoiding a number of list slots proportional to `n`. Integer storage can still grow with the number of digits. For random access, use a list or retain a recent window.

A generator can still retain a full input list through its local variables. Passing `(x*x for x in values)` prevents creation of a list of squares, but `values` continues to occupy memory. Generating the input from `range` or reading one measurement at a time also removes the need for that list.

| Expression | Data retained in addition to the input |
| --- | --- |
| `sum(x*x for x in values)` | Iterator state, current term and accumulator |
| `sum([x*x for x in values])` | Every square until summation ends |
| `sorted(values)` | A new list containing all input items |
| `values.sort()` | Reuses the original list and changes its order |

<a id="section-3"></a>

## Keep a fixed-size window

```python
def moving(data, width):
    if width <= 0:
        raise ValueError("width")
    buf = [0] * width
    total = 0
    n = 0
    for value in data:
        pos = n % width
        total -= buf[pos]
        buf[pos] = value
        total += value
        n += 1
        if n >= width:
            yield total / width

for avg in moving([1, 4, 7, 10, 13], 3):
    print(avg)
```

The outputs are 4, 7 and 10. The index `pos` wraps to zero. Subtract the outgoing value before overwriting it. An input shorter than one window produces no results.

For a window of width 3 the fourth reading replaces the first, and the fifth replaces the second. The physical order of the buffer differs from the chronological order once the write position wraps. Summation is independent of order. To read the oldest item after a complete window has been filled, use `buf[n % width]` with the updated count.

| Reading | Buffer after replacement | Sum | Output |
| --- | --- | --- | --- |
| 1 | `[1, 0, 0]` | 1 | None yet |
| 4 | `[1, 4, 0]` | 5 | None yet |
| 7 | `[1, 4, 7]` | 12 | 4 |
| 10 | `[10, 4, 7]` | 21 | 7 |
| 13 | `[10, 13, 7]` | 30 | 10 |

The generator yields `max(0, n - width + 1)` results for `n` inputs. Collecting those results with `list` would make the output storage grow with the input size. Consume each result in the loop to bound working storage by the window size.

<a id="section-4"></a>

## Locate allocation peaks

Reproduce with a smaller input, then vary the number and size of elements separately. If importing graphics triggers the error, keep temporary lists local to the computation and pass only its result to the drawing routine. Recursive calls retain multiple frames at once. Use a loop for a simple traversal.

An assignment such as `a = [x*x for x in a]` keeps the old list reachable while constructing the replacement. If the original sequence may be overwritten, update each position directly. A caller sharing that list will observe the change. Check the aliasing requirements before applying this transformation.

```python
a = [2, 3, 4]
for i in range(len(a)):
    a[i] *= a[i]
print(a)  # [4, 9, 16]
```
