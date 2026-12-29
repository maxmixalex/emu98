# 2. Lexical analysis

The lexical analyzer splits the source into tokens. Logical lines determine the statement boundaries seen by the parser.

<a id="section-1"></a>

## 2.1. Line structure

```text
line        ::= statement NEWLINE
indentation ::= INDENT statement+ DEDENT
```

A physical line ends at a line terminator or the end of the file. Outside a string, `#` starts a comment extending to the end of the physical line. Lines containing only whitespace or comments do not change the indentation level.

An open parenthesis, bracket or brace continues a logical line across physical lines. Leading spaces on continuation lines do not count towards indentation. A final backslash also joins physical lines. A comment cannot follow this backslash.

```python
total = (12 +  # first day
         18)
if total:
    print(total)
```

Leading whitespace on a logical line determines its indentation. Increasing the level emits an `INDENT`. A decrease emits one or more `DEDENT` tokens and must return to an earlier level.

At the start of a file the indentation stack contains zero. On an increase, the new width is pushed. On a decrease, widths are popped until the previous level is recovered. A width strictly between two earlier levels cannot close a block. The end of the file closes any remaining indented blocks.

```python
for i in range(3):
    if i:
        print(i,
              i * i)
    print("step")
print("done")
```

The significant widths are 0, 4, 8, 4 and 0. The fourth physical line continues the call, so its alignment creates no new block. The string `"step"` is printed three times. The last line follows both loops and conditionals and runs once.

<a id="section-2"></a>

## 2.2. Identifiers and keywords

```text
identifier ::= (letter | "_") (letter | digit | "_")*
letter     ::= "a"..."z" | "A"..."Z"
digit      ::= "0"..."9"
```

This production describes names that can be entered in the calculator editor. Case is significant. The following words must be spelled exactly as shown and cannot be used as ordinary names.

```text
False  None    True    and     as      assert   break
class  continue def    del     elif    else     except
finally for    from    global  if      import   in
is     lambda  nonlocal not    or      pass     raise
return try     while   with    yield
```

A keyword is recognized only as a complete token. `for2` and `is_ready` are valid names. A token boundary separates `not` from `in` in `x not in s`. Removing the space would form the single identifier `notin`. Names such as `list` and `print` refer to built-in objects through ordinary lookup. Assigning to them is legal and changes subsequent lookup in that scope.

On OS 3.50 `async` and `await` can be used as ordinary names. An `async def` declaration raises `SyntaxError`. A function that produces results incrementally can use [yield](python-08-functions.en.md#section-6) and a caller that explicitly requests each item.

<a id="section-3"></a>

## 2.3. String and bytes literals

Single or double quotes delimit a string. Triple quotes admit literal newlines. `\n`, `\t` and `\\` denote a newline, a tab and a backslash. A prefix of `r` preserves backslashes and `b` creates a bytes object. Adjacent string literals concatenate at compile time.

```python
print("a" "b" == "ab")
print(len("\n"), len(r"\n"))
print(b"A"[0])  # 65
```

**Version note.** OS 3.50 and 3.71 reject `f"..."`. Use `"x={}".format(x)` for substitution.

Within quotes, `#` is a character. A backslash can quote the delimiter itself. The escape `\x41` uses exactly two hexadecimal digits. To include an ordinary backslash before `n`, write `"\\n"` or `r"\n"`. A raw literal still needs an unescaped closing quote and therefore cannot end with a single backslash.

```python
print("a#b", "\x41", "a\"b")
print(len(b"\x00A"), b"\x00A"[1])
print("label" "42", "label" + str(42))
```

The zero byte is part of the data and counts towards the length. The last line constructs the same text twice, once from adjacent literals and once by evaluating an addition at run time.

<a id="section-4"></a>

## 2.4. Numeric literals

```text
integer   ::= decimal | binary | octal | hexadecimal
exponent  ::= ("e" | "E") ["+" | "-"] digit+
point     ::= digit+ "." digit* | "." digit+
float     ::= point [exponent] | digit+ exponent
imaginary ::= (digit+ | float) ("j" | "J")
```

Binary, octal and hexadecimal integers start with `0b`, `0o` and `0x` respectively. An imaginary literal produces a complex number with zero real part. A leading sign is an operator, so `-2**2` evaluates to `-4`.

The decimal point selects a floating-point literal even when the fractional part is empty. An exponent can follow a decimal integer without a point, as in `2e3`. An exponent sign belongs to the literal. The sign before its first digit remains a separate token. The suffix `j` must immediately follow its number, so `3 + 4j` consists of a real literal, an addition operator and an imaginary literal.

The calculator rejects digit separators in a numeric literal. On OS 3.50 both `1_000` and `0xA_F` raise `SyntaxError`. Write `1000` and `0xAF`. The underscore remains a valid character in a name such as `max_count`.

<a id="section-5"></a>

## 2.5. Operators and delimiters

Where more than one token is possible, the longest valid token is taken. For example, `**` in `a**b` is a single operator. See [Expressions](python-05-expressions.en.md) for associativity.
