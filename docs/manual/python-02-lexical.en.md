# 2. Lexical analysis

The lexical analyzer splits the source into tokens. Logical lines determine the statement boundaries seen by the parser.

<a id="section-1"></a>

## 2.1. Line structure

```text
newline ::= LF | CR LF | CR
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

A physical line can end with LF, CRLF or CR. The lexer emits `NEWLINE` at the end of a logical line. Rewriting the first example as `total = 12 + 18` leaves a single `NEWLINE` on the physical line containing `18` in either form.

The next example shows the token stream for a suite. The parentheses after `NAME` and `NUMBER` give the spelling in the source. Relative indentation of successive logical lines determines `INDENT` and `DEDENT`.

```text
if x:
    x += 1
y = x

"if" NAME(x) ":" NEWLINE
INDENT NAME(x) "+=" NUMBER(1) NEWLINE
DEDENT NAME(y) "=" NAME(x) NEWLINE
ENDMARKER
```

Indentation levels come from the leading whitespace of nonblank logical lines. The initial width is zero. A line indented further records a new width and produces one `INDENT`. A lesser width removes levels in turn and produces one `DEDENT` per level removed. The destination width must be one recorded earlier.

```python
def first_even(values):
    for x in values:
        if x % 2 == 0:
            return x
    return None

print(first_even([1, 3, 8]))
```

There are 12 leading spaces on `return x` and four on `return None`. Two consecutive `DEDENT` tokens between these statements close the suites of `if` and `for` respectively. The line beginning with `print` returns to zero, closing the function body.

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

Consecutive identifier characters form one token. For instance, `notin` is a name, whereas `not in` consists of two keywords forming one operation in a comparison. The spelling `x1` is a name and `x 1` gives two tokens. The spelling `obj.class` cannot refer to an attribute named `class` because the grammar requires an identifier after the dot. Use [getattr](python-11-builtins.en.md#api-getattr) for an attribute name held in a string.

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

**Literal concatenation**　Only adjacent literals of the same kind are concatenated at compile time. Parentheses allow comments and physical line breaks between them. Mixing bytes and text in `b"A" "B"` raises `SyntaxError`. Concatenation involving a variable requires an explicit operator.

```python
prompt = ("Time "  # first part
          "(ms)")
print(prompt)        # Time (ms)
print(b"A" b"B")     # b'AB'
```

| Source | Length | First element |
| --- | --- | --- |
| `"A\n"` | 2 | `"A"` |
| `r"A\n"` | 3 | `"A"` |
| `b"A\n"` | 2 | `65` |
| `"\x41"` | 1 | `"A"` |

<a id="section-4"></a>

## 2.4. Numeric literals

```text
integer   ::= decimal | binary | octal | hexadecimal
decimal   ::= digit+
binary    ::= ("0b" | "0B") ("0" | "1")+
octal     ::= ("0o" | "0O") ("0"..."7")+
hexadecimal ::= ("0x" | "0X") hexdigit+
hexdigit  ::= digit | "a"..."f" | "A"..."F"
exponent  ::= ("e" | "E") ["+" | "-"] digit+
point     ::= digit+ "." digit* | "." digit+
float     ::= point [exponent] | digit+ exponent
imaginary ::= (digit+ | float) ("j" | "J")
```

Binary, octal and hexadecimal integers start with `0b`, `0o` and `0x` respectively. An imaginary literal produces a complex number with zero real part. A leading sign is an operator, so `-2**2` evaluates to `-4`.

The decimal point selects a floating-point literal even when the fractional part is empty. An exponent can follow a decimal integer without a point, as in `2e3`. An exponent sign belongs to the literal. The sign before its first digit remains a separate token. The suffix `j` must immediately follow its number, so `3 + 4j` consists of a real literal, an addition operator and an imaginary literal.

The calculator rejects digit separators in a numeric literal. On OS 3.50 both `1_000` and `0xA_F` raise `SyntaxError`. Write `1000` and `0xAF`. The underscore remains a valid character in a name such as `max_count`.

OS 3.50 reads `012` as decimal 12. Octal `0o12` has decimal value 10. Omit unnecessary leading zeroes in decimal literals for files that must also parse on desktop Python 3. Preserve leading zeroes in identifiers such as `"012"` by using a string.

A decimal point needs digits on only one side. The forms `.25`, `0.25` and `25e-2` all give floating-point numbers. The exponent sign belongs to the number, so `1e-3` is a single token. An imaginary suffix must likewise adjoin the digits. The literal `2j` has imaginary part 2, whereas `2 * j` looks up an object named `j` and performs multiplication. There are three tokens in `3+2j`.

<a id="section-5"></a>

## 2.5. Operators and delimiters

Where more than one token is possible, the longest valid token is taken. For example, `**` in `a**b` is a single operator. See [Expressions](python-05-expressions.en.md) for associativity.

Operators include both single punctuation marks and sequences of adjacent marks. `//` denotes floor division. A comment starts with `#`. The comparison operators `not in` and `is not` each consist of two keywords.

```text
+   -   *   **   /   //   %
<<  >>  &   |    ^   ~
<   >   <=  >=   ==  !=
```

Delimiters separate parts of a construct. A comma can separate arguments or form an expression list. A colon can introduce a suite, separate keys and values or slice bounds, or introduce a parameter annotation. The following group also includes assignment, augmented assignment and the return annotation marker.

```text
(   )   [   ]   {   }   ,   :   .   ;   @   ->
=   +=  -=  *=  /=  //= %=  **=
<<= >>= &=  |=  ^=
```

`...` denotes the ellipsis object. OS 3.50 does not support assignment expressions with `:=`. To use one call result in both a test and its suite, save it in a separate assignment first.
