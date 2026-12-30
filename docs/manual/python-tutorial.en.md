# The Python Tutorial

Python is an easy to learn, powerful programming language. It has efficient high-level data structures and a simple but effective approach to object-oriented programming. Its elegant syntax and dynamic typing, together with its interpreted nature, make it an ideal language for scripting and rapid application development on most platforms.

This tutorial introduces the basic concepts and features of the Python language and system informally. It assumes a basic understanding of programming. Having an interpreter handy is helpful, but the examples are self-contained and the tutorial can be read offline.

At the calculator’s PYTHON file list press [[key:F4]] (SHELL) for interactive mode. Transcripts use `>>>` as the primary prompt and `...` for continuation lines. Multiline programs can be opened in the Emu98 program editor. For differences between the calculator and a computer see [Versions and compatibility](python-versions.en.md).

For descriptions of standard objects and modules, see [The Python Built-in Objects Reference](python-builtins.en.md) and [The Python Standard Library](python-library.en.md). The [Python Language Reference](python-language.en.md) gives a more formal definition of the language.

This tutorial does not attempt to cover every feature, or even every commonly used feature. It introduces many of Python’s most useful features and gives a sense of the language’s style. After reading it you will be able to read and write Python modules and programs and explore the standard library.

- [1. Whetting Your Appetite](python-intro.en.md)

- [2. Using the Python Interpreter](python-interpreter.en.md)
  - [2.1. Invoking the Interpreter](python-interpreter.en.md#section-1)
  - [2.2. Interactive Mode](python-interpreter.en.md#section-2)
  - [2.3. Running a Script from a File](python-interpreter.en.md#section-3)
  - [2.4. Source Code Encoding](python-interpreter.en.md#section-4)

- [3. An Informal Introduction to Python](python-arithmetic.en.md)
  - [3.1. Using Python as a Calculator](python-arithmetic.en.md#section-1)
  - [3.2. Text](python-arithmetic.en.md#section-2)
  - [3.3. Lists](python-arithmetic.en.md#section-3)
  - [3.4. First Steps Towards Programming](python-arithmetic.en.md#section-4)

- [4. More Control Flow Tools](python-decisions.en.md)
  - [4.1. The if Statement](python-decisions.en.md#section-1)
  - [4.2. The for Statement](python-decisions.en.md#section-2)
  - [4.3. The range() Function](python-decisions.en.md#section-3)
  - [4.4. The break and continue Statements](python-decisions.en.md#section-4)
  - [4.5. The else Clause on Loops](python-decisions.en.md#section-5)
  - [4.6. The pass Statement](python-decisions.en.md#section-6)

- [5. Defining Functions](python-functions.en.md)
  - [5.1. The Fibonacci Series](python-functions.en.md#section-1)
  - [5.2. Default Argument Values](python-functions.en.md#section-2)
  - [5.3. Mutable Default Values](python-functions.en.md#section-3)
  - [5.4. Keyword Arguments](python-functions.en.md#section-4)
  - [5.5. Arbitrary Argument Lists and Unpacking](python-functions.en.md#section-5)
  - [5.6. Lambda Expressions](python-functions.en.md#section-6)
  - [5.7. Documentation Strings](python-functions.en.md#section-7)

- [6. Data Structures](python-data.en.md)
  - [6.1. More on Lists](python-data.en.md#section-1)
  - [6.2. Using Lists as Stacks and Queues](python-data.en.md#section-2)
  - [6.3. List Comprehensions](python-data.en.md#section-3)
  - [6.4. Nested List Comprehensions](python-data.en.md#section-4)
  - [6.5. The del Statement](python-data.en.md#section-5)
  - [6.6. Tuples and Sequences](python-data.en.md#section-6)
  - [6.7. Sets](python-data.en.md#section-7)
  - [6.8. Dictionaries](python-data.en.md#section-8)
  - [6.9. Looping Techniques](python-data.en.md#section-9)
  - [6.10. More on Conditions](python-data.en.md#section-10)
  - [6.11. Comparing Sequences](python-data.en.md#section-11)

- [7. Modules](python-tmodules.en.md)
  - [7.1. Creating a Module](python-tmodules.en.md#section-1)
  - [7.2. More on Modules](python-tmodules.en.md#section-2)
  - [7.3. Initialising Modules](python-tmodules.en.md#section-3)
  - [7.4. Module and File Names](python-tmodules.en.md#section-4)

- [8. Input and Output](python-tio.en.md)
  - [8.1. str and repr](python-tio.en.md#section-1)
  - [8.2. The String format() Method](python-tio.en.md#section-2)
  - [8.3. Reading from the Keyboard](python-tio.en.md#section-3)
  - [8.4. Reading Data from a Module](python-tio.en.md#section-4)

- [9. Errors and Exceptions](python-terrors.en.md)
  - [9.1. Syntax Errors](python-terrors.en.md#section-1)
  - [9.2. Handling Exceptions](python-terrors.en.md#section-2)
  - [9.3. Exception Arguments](python-terrors.en.md#section-3)
  - [9.4. Raising Exceptions](python-terrors.en.md#section-4)
  - [9.5. User-defined Exceptions](python-terrors.en.md#section-5)
  - [9.6. Defining Clean-up Actions](python-terrors.en.md#section-6)

- [10. Classes](python-tclasses.en.md)
  - [10.1. Names and Objects](python-tclasses.en.md#section-1)
  - [10.2. Python Scopes and Namespaces](python-tclasses.en.md#section-2)
  - [10.3. Scopes and Namespaces Example](python-tclasses.en.md#section-3)
  - [10.4. Class Definition Syntax](python-tclasses.en.md#section-4)
  - [10.5. Class Objects](python-tclasses.en.md#section-5)
  - [10.6. Instance Objects](python-tclasses.en.md#section-6)
  - [10.7. Method Objects](python-tclasses.en.md#section-7)
  - [10.8. Class and Instance Variables](python-tclasses.en.md#section-8)
  - [10.9. Inheritance](python-tclasses.en.md#section-9)
  - [10.10. Special Methods](python-tclasses.en.md#section-10)

- [11. Iterators and Generators](python-titer.en.md)
  - [11.1. Iterators](python-titer.en.md#section-1)
  - [11.2. Generators](python-titer.en.md#section-2)
  - [11.3. Generator Expressions](python-titer.en.md#section-3)
  - [11.4. Combining Iterators](python-titer.en.md#section-4)

- [12. Brief Tour of the Standard Library](python-tstdlib.en.md)
  - [12.1. Mathematics](python-tstdlib.en.md#section-1)
  - [12.2. Random Choices](python-tstdlib.en.md#section-2)
  - [12.3. Complex Numbers](python-tstdlib.en.md#section-3)
  - [12.4. The dir() Function](python-tstdlib.en.md#section-4)

- [13. Drawing on the Screen](python-draw.en.md)
  - [13.1. The Drawing Buffer](python-draw.en.md#section-1)
  - [13.2. Choosing a Scale](python-draw.en.md#section-2)
  - [13.3. Clipping and Boundaries](python-draw.en.md#section-3)
  - [13.4. Labels and Spacing](python-draw.en.md#section-4)
  - [13.5. Turtle Graphics](python-draw.en.md#section-5)
  - [13.6. Pen Control](python-draw.en.md#section-6)

- [14. Sharing Programs Between a Computer and a Calculator](python-tportable.en.md)
  - [14.1. Executing Modules as Scripts](python-tportable.en.md#section-1)
  - [14.2. Syntax and Optional Modules](python-tportable.en.md#section-2)
  - [14.3. Program Entry Points](python-tportable.en.md#section-3)
  - [14.4. Separating Calculation and Display](python-tportable.en.md#section-4)
  - [14.5. Organising Source Files](python-tportable.en.md#section-5)

- [15. Floating-Point Arithmetic, Issues and Limitations](python-tfloats.en.md)
  - [15.1. Representation Error](python-tfloats.en.md#section-1)
  - [15.2. Rounding and Summation](python-tfloats.en.md#section-2)
  - [15.3. Comparing Approximations](python-tfloats.en.md#section-3)
  - [15.4. Subtracting Nearby Values](python-tfloats.en.md#section-4)

- [16. Appendix](python-tappendix.en.md)
  - [16.1. Interactive Mode](python-tappendix.en.md#section-1)
  - [16.2. Error Handling](python-tappendix.en.md#section-2)
  - [16.3. Coding Style](python-tappendix.en.md#section-3)
