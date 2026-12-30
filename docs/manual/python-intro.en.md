# 1. Whetting Your Appetite

On a calculator it usually takes little effort to recall a calculation, change a number and press [[key:EXE]]. Suppose you have dozens of measurements to convert, and need to identify the largest error. Editing each expression soon becomes tedious. You might also want to keep the original readings and try a different formula.

Consider measuring the period of a pendulum. To reduce timing error, record the time in seconds for ten swings at a time. With the readings in a list, you can use the SHELL to convert them to periods and calculate the mean.

```pycon
>>> times = [15.1, 14.9, 15.0]
>>> periods = [t / 10 for t in times]
>>> print(periods)
[1.51, 1.49, 1.5]
>>> sum(periods) / len(periods)
1.5
```

Next time you might count twenty swings instead. Make the count a parameter, put the calculation in a function and save it in `period.py`. Now you only have to supply the readings and the count.

```python
def mean_period(times, swings):
    return sum(times) / (len(times) * swings)

print(mean_period([15.1, 14.9, 15.0], 10))
```

Edit the file on the calculator or open the example in the Emu98 [program editor](python-17-editor.en.md). The [debugger](python-18-debug.en.md) lets you inspect the arguments and step through the function.

Python is simple to use but a real programming language, offering much more structure and support for large programs than shell scripts or batch files can offer. It offers more error checking than C, and as a very high level language it has high level data types built in, such as flexible arrays and dictionaries. Its general data types make Python applicable to a larger problem domain than Awk or even Perl, yet many things are at least as easy in Python.

Python lets you split your program into modules that can be reused in other Python programs. On the calculator you can keep frequently used functions in a single file. Import the module either at the SHELL prompt or from another program.

Python is an interpreted language, which can save you considerable time during program development because no compilation and linking is necessary. The interpreter can be used interactively, which makes it easy to experiment with features of the language, write throwaway programs, or test functions during bottom-up program development. It is also a handy desk calculator.

Python enables programs to be written compactly and readably. Programs written in Python are typically much shorter than equivalent C, C++ or Java programs for several reasons.

- The high level data types allow you to express complex operations in a single statement.
- Indentation groups statements into blocks.
- No variable or argument declarations are necessary.

By the way, the language is named after the BBC show “Monty Python’s Flying Circus” and has nothing to do with reptiles. Making references to Monty Python skits in documentation is encouraged!

The rest of the tutorial introduces various features of the Python language and system through examples. It begins with simple expressions, statements and data types, moves on to functions and modules, and finally touches upon more advanced concepts such as exceptions and user-defined classes.
