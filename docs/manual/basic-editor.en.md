# Entering commands in the editor

## Entering tokens

The program editor converts text to tokens understood by the calculator. For example, `If ` includes a trailing space. Use **Insert command** or request completion with Ctrl+Space to insert the command with its required spacing. The cursor moves over a whole command at a time and deletion removes the whole token.

| Computer keyboard | Meaning in an expression |
| --- | --- |
| `->` | `->` |
| `=>` | `=>` |
| `<=`　`>=` | `≤`　`≥` |
| `!=`　`<>` | `≠` |
| `*`　`/`　`^` | Multiplication, division, exponentiation |

Use the character picker to locate a symbol by shape or byte code. When the editor can extract the font from the current ROM it can display the calculator glyphs.

## Reading and revising source

Press Ctrl+Shift+Space for the parameters of the current command. If several forms are available, switch between them with Alt+↑ and Alt+↓. Hold Ctrl while turning the mouse wheel to change the font size. Ctrl+0 restores the default.

Ctrl+F opens Find. F3 and Shift+F3 move to the next and previous matches. Ctrl+H expands Replace. When renaming a variable, check matches in prompts and program names before proceeding. One Ctrl+Z undoes a Replace All operation.
