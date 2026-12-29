# The Python tutorial

The tutorial follows a set of measurements through arithmetic, branching, collections, functions and graphics. Except in the modules chapter, each code block can run as a separate `.py` file. Try short expressions individually at the shell prompt. Enter indented suites in a script.

**Preparation** Open PYTHON on the calculator, or open the Program Editor from Tools in Emu98 and select CASIO Python. Name the file `test.py`. See [creating and running a script](python-files.en.md).

- [1. Your first session](python-intro.en.md)
  - [1.1. Calculate an interval](python-intro.en.md#section-1)
  - [1.2. Vary the input](python-intro.en.md#section-2)
  - [1.3. Exercise](python-intro.en.md#section-3)

- [2. Numbers and strings](python-arithmetic.en.md)
  - [2.1. Measure a period](python-arithmetic.en.md#section-1)
  - [2.2. Construct a label](python-arithmetic.en.md#section-2)
  - [2.3. Exercise](python-arithmetic.en.md#section-3)

- [3. Conditions, loops and input validation](python-decisions.en.md)
  - [3.1. Filter readings](python-decisions.en.md#section-1)
  - [3.2. Validate input](python-decisions.en.md#section-2)
  - [3.3. Exercise](python-decisions.en.md#section-3)

- [4. Structuring data](python-data.en.md)
  - [4.1. Lists and tuples](python-data.en.md#section-1)
  - [4.2. Counting by group with a dictionary](python-data.en.md#section-2)
  - [4.3. Exercise](python-data.en.md#section-3)

- [5. Functions and modules](python-functions.en.md)
  - [5.1. Name a calculation](python-functions.en.md#section-1)
  - [5.2. Import the calculation](python-functions.en.md#section-2)
  - [5.3. Exercise](python-functions.en.md#section-3)

- [6. Displaying the results](python-draw.en.md)
  - [6.1. Choose a scale](python-draw.en.md#section-1)
  - [6.2. Check the display range](python-draw.en.md#section-2)
  - [6.3. Exercise](python-draw.en.md#section-3)

**Input and output in examples**　In an interactive transcript, enter only the text to the right of `>>>` and press [[key:EXE]]. Lines without a prompt show the calculator’s response. A `#` starts a comment in a program. Comments giving expected results may be omitted.

<a id="section-1"></a>

## Preparing the measurements

Each reading records one period in milliseconds. The run number starts at 1, while a Python list starts at index 0. Keep the raw data, including readings you will exclude from a calculation. You will need them to explain the graph.

| Run | Index | Time (ms) | Included in the mean |
| --- | --- | --- | --- |
| 1 | 0 | 1010 | Yes |
| 2 | 1 | 945 | No |
| 3 | 2 | 1020 | Yes |
| 4 | 3 | 970 | Yes |

```python
times = [1010, 945, 1020, 970]
print(len(times), sum(times))
print(times[1])
```

The first line of output should be `4 3945`. The next is `945`. The selection rule in lesson 3 removes this reading, leaving 3 periods totaling 3,000 ms. If the final average is 986.25 ms, check which values reached the addition.
