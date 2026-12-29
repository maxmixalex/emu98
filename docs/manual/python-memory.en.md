# Reducing peak memory

[CASIO Python](python.en.md) » [Topic guides](python-howto.en.md) » Reducing peak memory  |  [Previous](python-transform.en.md)  |  [Next](python-faq.en.md)

## Separate storage from working memory

Storage memory holds the source. At runtime the interpreter also allocates compiled code, frames, containers and strings. A file can fit in storage while its simultaneous intermediate results exceed working memory. For `MemoryError`, locate the failed allocation.

## Produce values on demand

```python
def sumsq(n):
    return sum(i * i for i in range(n))

print(sumsq(10))  # 285
```

Building `[i*i for i in range(n)]` keeps the full list during summation. A generator supplies terms individually, avoiding a number of list slots proportional to `n`. Integer storage can still grow with the number of digits. For random access, use a list or retain a recent window.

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

## Locate allocation peaks

Reproduce with a smaller input, then vary the number and size of elements separately. If importing graphics triggers the error, keep temporary lists local to the computation and pass only its result to the drawing routine. Recursive calls retain multiple frames at once. Use a loop for a simple traversal.
