# Searching this manual

<a id="section-1"></a>

## Find an interface by name

Open Index in the sidebar and type a complete name or a prefix, such as `math.sqrt` or `list.ap`. Press Enter on `math.sqrt` to visit the signature. Use `casioplot.set_pixel` to distinguish an API entry from a mention of `set_pixel`.

Matching ignores letter case. The index selects a whole-name match first, then a name beginning with the query, then a name containing it. For instance, `pixel` matches both `casioplot.get_pixel` and `casioplot.set_pixel`. The word `cp` in a program is a local alias. Look under `casioplot` for the definition or use text search for the example.

<a id="section-2"></a>

## Find a code fragment or error message

Press Ctrl+F to open full-text search. Enter `ValueError` to see occurrences in language rules, function descriptions and code. Use F3 for the next match and Shift+F3 for the previous one. Use Show in the toolbar to restore a hidden sidebar.

Search treats the query as literal text within a paragraph or line of code. Spaces inside the query matter. A dot in `math.sqrt` matches a period, and parentheses are ordinary characters. Choose the shortest distinctive part of a message when the rest contains a file name, line number or input value.

| Query | What the matches distinguish |
| --- | --- |
| `math.sqrt(` | Function signatures and calls that include the module name |
| `sqrt` | Imports and calls using a shorter name as well |
| `[::-1]` | Reversal examples for different sequence types |
| `Invalid Data Size` | The calculator editor's size restriction |

A result names its enclosing section. Multiple occurrences in one section produce separate matches. Select a match to see the text in context. If a translated heading changes, searching by the unchanged function or exception name works in either language.

<a id="section-3"></a>

## Browse by subject

Select a chapter in the [complete table of contents](python-contents.en.md) to open its page. Back and Forward on the toolbar follow the order of visits. To compare two functions, open their index entries in turn and use Back and Forward to switch between them.

Different sections answer different aspects of a question. For example, the [programming FAQ](python-faq-code.en.md#section-3) explains why a list seems to vanish after `a = a.sort()`. The [list.sort](python-12-methods.en.md#api-list.sort) entry specifies optional arguments and the result. To understand how other names can still refer to the old list after the assignment, see [containers and references](python-03-collections.en.md#section-3).
