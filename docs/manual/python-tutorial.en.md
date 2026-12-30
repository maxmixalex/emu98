# The Python tutorial

For a single circle, it is easy enough to type the formula for its area on the calculator. With a collection of diameters, you may also want to find the largest area and arrange the results in order. Typing the formula again each time quickly becomes tedious. In Python you can give the formula a name, keep it alongside your data and change either as the problem evolves.

This tutorial introduces the language used in PYTHON mode. Some ideas will be familiar from other calculator modes, such as lists, functions and coordinate systems. Python has its own names, objects and rules for operating on them. A little familiarity with expressions and variables will suffice. We start by turning expressions into programs, consider how to organise data and code, then put these ideas to work in numerical and graphical applications.

In an interactive session, the SHELL prompt `>>>` precedes what you type. Lines without a prompt show the interpreter’s reply. Program listings give the actual contents of a file. In Emu98 you can open a listing directly in the program editor. Files in the examples have the suffix `.py`. Keep files used by the same example together.

See the [language reference](python-language.en.md) for the precise meaning of a statement and the [library reference](python-library.en.md) for calling conventions, return values and model requirements.

- [1. A first encounter](python-intro.en.md)
  - [1.1. Minutes and seconds](python-intro.en.md#section-1)
  - [1.2. Names and assignment](python-intro.en.md#section-2)
  - [1.3. Working through a sequence](python-intro.en.md#section-3)
  - [1.4. Keeping the results](python-intro.en.md#section-4)

- [2. Using the interpreter](python-interpreter.en.md)
  - [2.1. Entering commands at the prompt](python-interpreter.en.md#section-1)
  - [2.2. Reading a program from a file](python-interpreter.en.md#section-2)
  - [2.3. After a program finishes](python-interpreter.en.md#section-3)
  - [2.4. How source files are stored](python-interpreter.en.md#section-4)

- [3. Numbers, strings and lists](python-arithmetic.en.md)
  - [3.1. Integers and floating-point numbers](python-arithmetic.en.md#section-1)
  - [3.2. Representing data as text](python-arithmetic.en.md#section-2)
  - [3.3. Sequences you can change](python-arithmetic.en.md#section-3)
  - [3.4. Two names for one list](python-arithmetic.en.md#section-4)

- [4. Control flow](python-decisions.en.md)
  - [4.1. The if statement](python-decisions.en.md#section-1)
  - [4.2. for and range](python-decisions.en.md#section-2)
  - [4.3. The while statement](python-decisions.en.md#section-3)
  - [4.4. Leaving a loop early](python-decisions.en.md#section-4)
  - [4.5. Combining conditions](python-decisions.en.md#section-5)

- [5. Defining functions](python-functions.en.md)
  - [5.1. Parameters, arguments and return values](python-functions.en.md#section-1)
  - [5.2. Default values and keyword arguments](python-functions.en.md#section-2)
  - [5.3. Changing an argument](python-functions.en.md#section-3)
  - [5.4. Passing functions as arguments](python-functions.en.md#section-4)
  - [5.5. Passing a collection of arguments](python-functions.en.md#section-5)

- [6. Data structures](python-data.en.md)
  - [6.1. Using lists as stacks](python-data.en.md#section-1)
  - [6.2. Tuples, unpacking and comprehensions](python-data.en.md#section-2)
  - [6.3. Grouping data with dictionaries](python-data.en.md#section-3)
  - [6.4. Sets and membership](python-data.en.md#section-4)
  - [6.5. Nested lists](python-data.en.md#section-5)

- [7. Modules](python-tmodules.en.md)
  - [7.1. A first module](python-tmodules.en.md#section-1)
  - [7.2. Where names come from](python-tmodules.en.md#section-2)
  - [7.3. What happens on import](python-tmodules.en.md#section-3)
  - [7.4. File and module names](python-tmodules.en.md#section-4)

- [8. Input and output](python-tio.en.md)
  - [8.1. Two representations of a string](python-tio.en.md#section-1)
  - [8.2. Arranging the output](python-tio.en.md#section-2)
  - [8.3. Reading numbers from the keyboard](python-tio.en.md#section-3)
  - [8.4. Getting data from a file](python-tio.en.md#section-4)

- [9. Errors and exceptions](python-terrors.en.md)
  - [9.1. Syntax errors](python-terrors.en.md#section-1)
  - [9.2. Exceptions during execution](python-terrors.en.md#section-2)
  - [9.3. Raising and handling exceptions](python-terrors.en.md#section-3)
  - [9.4. Cleaning up](python-terrors.en.md#section-4)

- [10. Classes](python-tclasses.en.md)
  - [10.1. Classes and instances](python-tclasses.en.md#section-1)
  - [10.2. How a method gets its instance](python-tclasses.en.md#section-2)
  - [10.3. Class and instance variables](python-tclasses.en.md#section-3)
  - [10.4. Inheritance](python-tclasses.en.md#section-4)
  - [10.5. Supporting familiar operations](python-tclasses.en.md#section-5)

- [11. Iterators and generators](python-titer.en.md)
  - [11.1. What an iterator remembers](python-titer.en.md#section-1)
  - [11.2. Producing values with yield](python-titer.en.md#section-2)
  - [11.3. Generator expressions](python-titer.en.md#section-3)
  - [11.4. Combining iterators](python-titer.en.md#section-4)

- [12. A tour of the standard library](python-tstdlib.en.md)
  - [12.1. Mathematical functions](python-tstdlib.en.md#section-1)
  - [12.2. Random choices](python-tstdlib.en.md#section-2)
  - [12.3. Complex numbers](python-tstdlib.en.md#section-3)
  - [12.4. Finding available modules](python-tstdlib.en.md#section-4)

- [13. Drawing on the screen](python-draw.en.md)
  - [13.1. Drawing points and displaying them](python-draw.en.md#section-1)
  - [13.2. Choosing a scale for measurements](python-draw.en.md#section-2)
  - [13.3. Edges of the picture](python-draw.en.md#section-3)
  - [13.4. Labels and spacing](python-draw.en.md#section-4)
  - [13.5. Choosing a drawing tool](python-draw.en.md#section-5)

- [14. Sharing programs with a computer](python-tportable.en.md)
  - [14.1. Separating calculation from presentation](python-tportable.en.md#section-1)
  - [14.2. Syntax and module availability](python-tportable.en.md#section-2)
  - [14.3. Choosing an entry point](python-tportable.en.md#section-3)
  - [14.4. Keeping the files editable](python-tportable.en.md#section-4)

- [15. Floating-point arithmetic and its limits](python-tfloats.en.md)
  - [15.1. Which fractions have a finite representation?](python-tfloats.en.md#section-1)
  - [15.2. When to round](python-tfloats.en.md#section-2)
  - [15.3. Comparing two approximations](python-tfloats.en.md#section-3)
  - [15.4. Rearranging a calculation](python-tfloats.en.md#section-4)

- [16. From a tide table to a graph](python-tide.en.md)
  - [16.1. Choosing a representation](python-tide.en.md#section-1)
  - [16.2. Between observations](python-tide.en.md#section-2)
  - [16.3. Leaving space for labels and axes](python-tide.en.md#section-3)
  - [16.4. Drawing the curve](python-tide.en.md#section-4)
  - [16.5. Going back from the graph to the data](python-tide.en.md#section-5)
