# 2. Lexical analysis

[CASIO Python](python.en.md) » 2. Lexical analysis　|　[previous](python-01-files.en.md)　|　[next](python-03-collections.en.md)

The lexical analyzer splits the source into tokens. Logical lines determine the statement boundaries seen by the parser.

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

## 2.3. String and bytes literals

Single or double quotes delimit a string. Triple quotes admit literal newlines. `\n`, `\t` and `\\` denote a newline, a tab and a backslash. A prefix of `r` preserves backslashes and `b` creates a bytes object. Adjacent string literals concatenate at compile time.

```python
print("a" "b" == "ab")
print(len("\n"), len(r"\n"))
print(b"A"[0])  # 65
```

**Version note.** OS 3.50 and 3.71 reject `f"..."`. Use `"x={}".format(x)` for substitution.

## 2.4. Numeric literals

```text
integer   ::= decimal | binary | octal | hexadecimal
exponent  ::= ("e" | "E") ["+" | "-"] digit+
point     ::= digit+ "." digit* | "." digit+
float     ::= point [exponent] | digit+ exponent
imaginary ::= (digit+ | float) ("j" | "J")
```

Binary, octal and hexadecimal integers start with `0b`, `0o` and `0x` respectively. An imaginary literal produces a complex number with zero real part. A leading sign is an operator, so `-2**2` evaluates to `-4`.

## 2.5. Operators and delimiters

Where more than one token is possible, the longest valid token is taken. For example, `**` in `a**b` is a single operator. See [Expressions](python-05-expressions.en.md) for associativity.

[CASIO Python](python.en.md) » 2. Lexical analysis　|　[previous](python-01-files.en.md)　|　[next](python-03-collections.en.md)
