# Unicode HOWTO

This HOWTO discusses Python’s support for Unicode, and explains various problems that people commonly encounter when trying to work with Unicode.

<a id="section-1"></a>

## Definitions

Today's programs need to be able to handle a wide variety of characters. Applications are often internationalized to display messages and output in a variety of user-selectable languages; the same program might need to output an error message in English, French, Japanese, Hebrew, or Russian. Web content can be written in any of these languages and can also include a variety of emoji symbols. Python's string type uses the Unicode Standard for representing characters, which lets Python programs work with all these different possible characters.

Unicode is a specification that aims to list every character used by human languages and give each character its own unique code. The Unicode specifications are continually revised and updated to add new languages and symbols.

A **character** is the smallest possible component of a text. 'A', 'B', 'C', etc., are all different characters. So are 'È' and 'Í'. Characters vary depending on the language or context you're talking about. For example, there's a character for "Roman Numeral One", 'Ⅰ', that's separate from the uppercase letter 'I'. They'll usually look the same, but these are two different characters that have different meanings.

The Unicode standard describes how characters are represented by **code points**. A code point value is an integer in the range 0 to 0x10FFFF (about 1.1 million values, the actual number assigned is less than that). In the standard and in this document, a code point is written using the notation `U+265E` to mean the character with value `0x265e` (9,822 in decimal).

The Unicode standard contains a lot of tables listing characters and their corresponding code points:

```text
0061    'a'; LATIN SMALL LETTER A
0062    'b'; LATIN SMALL LETTER B
0063    'c'; LATIN SMALL LETTER C
...
007B    '{'; LEFT CURLY BRACKET
...
2167    'Ⅷ'; ROMAN NUMERAL EIGHT
2168    'Ⅸ'; ROMAN NUMERAL NINE
...
265E    '♞'; BLACK CHESS KNIGHT
265F    '♟'; BLACK CHESS PAWN
...
1F600   '😀'; GRINNING FACE
1F609   '😉'; WINKING FACE
...
```

Strictly, these definitions imply that it's meaningless to say 'this is character `U+265E`'. `U+265E` is a code point, which represents some particular character; in this case, it represents the character 'BLACK CHESS KNIGHT', '♞'. In informal contexts, this distinction between code points and characters will sometimes be forgotten.

A character is represented on a screen or on paper by a set of graphical elements that's called a **glyph**. The glyph for an uppercase A, for example, is two diagonal strokes and a horizontal stroke, though the exact details will depend on the font being used. Most Python code doesn't need to worry about glyphs; figuring out the correct glyph to display is generally the job of a GUI toolkit or a terminal's font renderer.

<a id="section-2"></a>

## Encodings

To summarize the previous section: a Unicode string is a sequence of code points, which are numbers from 0 through `0x10FFFF` (1,114,111 decimal). This sequence of code points needs to be represented in memory as a set of **code units**, and **code units** are then mapped to 8-bit bytes. The rules for translating a Unicode string into a sequence of bytes are called a **character encoding**, or just an **encoding**.

The first encoding you might think of is using 32-bit integers as the code unit, and then using the CPU’s representation of 32-bit integers. Each code point would take four bytes and the string `"Python"` would take 24 bytes. Different processors can order the bytes differently.

Therefore this encoding isn't used very much, and people instead choose other encodings that are more efficient and convenient, such as UTF-8.

UTF-8 is one of the most commonly used encodings, and Python often defaults to using it. UTF stands for "Unicode Transformation Format", and the '8' means that 8-bit values are used in the encoding. (There are also UTF-16 and UTF-32 encodings, but they are less frequently used than UTF-8.) UTF-8 uses the following rules:

If a code point is less than 128, it is represented by the corresponding byte value. Other code points are represented by sequences of two, three or four bytes.

<a id="section-3"></a>

## The String Type in Desktop Python

Since Python 3.0, the language's `str` type contains Unicode characters, meaning any string created using `"unicode rocks!"`, `'unicode rocks!'`, or the triple-quoted string syntax is stored as Unicode.

The default encoding for Python source code is UTF-8, so you can simply include a Unicode character in a string literal.

```pycon
>>> s = "é"
>>> len(s)
1
>>> ord(s)
233
>>> s.encode("utf-8")
b'\xc3\xa9'
```

One-character Unicode strings can also be created with the `chr` built-in function, which takes integers and returns a Unicode string of length 1 that contains the corresponding code point. The reverse operation is the built-in `ord` function that takes a one-character Unicode string and returns the code point value.

```pycon
>>> chr(233)
'é'
>>> ord("é")
233
```

<a id="section-4"></a>

## Strings and Bytes on the Calculator

The calculator’s interpreter indexes strings by byte. The same UTF-8 sequence still represents one character, but `len` and indexing expose two elements. The transcript above was produced by desktop Python. Run the following script on the calculator.

```python
data = b"\xc3\xa9"
s = str(data, "utf-8")
print(len(s))
print(ord(s[0]), ord(s[1]))
```

The results are `2` and `195 169`. These numbers are exactly the two bytes of the encoding, `0xC3` and `0xA9`. Slicing such text by byte may split a character in two.

The calculator has no `str.encode` or `bytes.decode` method. See [Bytes and Integers](python-12-methods.en.md#section-7) for constructors and indexing, and [Transferring files](python-transfer.en.md) for characters the calculator editor accepts.
