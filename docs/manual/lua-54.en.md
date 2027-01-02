# Lua 5.4 Reference Manual

These sections reproduce the Lua 5.4.8 Reference Manual bundled with Emu98. They retain the original section numbers, examples and references to other parts of the book. The notes at the top describe the host environment.

> [!NOTE]
> Scripts have the base, math, string, utf8 and table libraries. The coroutine, module, file, operating system and debug libraries are unavailable. The extracts include grammar productions and equivalences. See the tutorial for complete scripts.

- [2.1 - Values and Types](lua-54-01.en.md)
  - [Lua 5.4.8, section 2.1](lua-54-01.en.md#section-1)

- [2.2 - Environments and the Global Environment](lua-54-02.en.md)
  - [Lua 5.4.8, section 2.2](lua-54-02.en.md#section-1)

- [2.3 - Error Handling](lua-54-03.en.md)
  - [Lua 5.4.8, section 2.3](lua-54-03.en.md#section-1)

- [2.4 - Metatables and Metamethods](lua-54-04.en.md)
  - [Lua 5.4.8, section 2.4](lua-54-04.en.md#section-1)

- [3.1 - Lexical Conventions](lua-54-05.en.md)
  - [Lua 5.4.8, section 3.1](lua-54-05.en.md#section-1)

- [3.2 - Variables](lua-54-06.en.md)
  - [Lua 5.4.8, section 3.2](lua-54-06.en.md#section-1)

- [3.3 - Statements](lua-54-07.en.md)
  - [Lua 5.4.8, section 3.3](lua-54-07.en.md#section-1)
  - [3.3.1 - Blocks](lua-54-07.en.md#section-2)
  - [3.3.2 - Chunks](lua-54-07.en.md#section-3)
  - [3.3.3 - Assignment](lua-54-07.en.md#section-4)
  - [3.3.4 - Control Structures](lua-54-07.en.md#section-5)
  - [3.3.5 - For Statement](lua-54-07.en.md#section-6)
  - [The numerical for loop](lua-54-07.en.md#section-7)
  - [The generic for loop](lua-54-07.en.md#section-8)
  - [3.3.6 - Function Calls as Statements](lua-54-07.en.md#section-9)
  - [3.3.7 - Local Declarations](lua-54-07.en.md#section-10)
  - [3.3.8 - To-be-closed Variables](lua-54-07.en.md#section-11)

- [3.4 - Expressions](lua-54-08.en.md)
  - [Lua 5.4.8, section 3.4](lua-54-08.en.md#section-1)
  - [3.4.1 - Arithmetic Operators](lua-54-08.en.md#section-2)
  - [3.4.2 - Bitwise Operators](lua-54-08.en.md#section-3)
  - [3.4.3 - Coercions and Conversions](lua-54-08.en.md#section-4)
  - [3.4.4 - Relational Operators](lua-54-08.en.md#section-5)
  - [3.4.5 - Logical Operators](lua-54-08.en.md#section-6)
  - [3.4.6 - Concatenation](lua-54-08.en.md#section-7)
  - [3.4.7 - The Length Operator](lua-54-08.en.md#section-8)
  - [3.4.8 - Precedence](lua-54-08.en.md#section-9)
  - [3.4.9 - Table Constructors](lua-54-08.en.md#section-10)
  - [3.4.10 - Function Calls](lua-54-08.en.md#section-11)
  - [3.4.11 - Function Definitions](lua-54-08.en.md#section-12)
  - [3.4.12 - Lists of expressions, multiple results, and adjustment](lua-54-08.en.md#section-13)

- [3.5 - Visibility Rules](lua-54-09.en.md)
  - [Lua 5.4.8, section 3.5](lua-54-09.en.md#section-1)

- [6.1 - Basic Functions](lua-54-10.en.md)
  - [Lua 5.4.8, section 6.1](lua-54-10.en.md#section-1)

- [6.4 - String Manipulation](lua-54-11.en.md)
  - [Lua 5.4.8, section 6.4](lua-54-11.en.md#section-1)
  - [6.4.1 - Patterns](lua-54-11.en.md#section-18)
  - [6.4.2 - Format Strings for Pack and Unpack](lua-54-11.en.md#section-24)

- [6.5 - UTF-8 Support](lua-54-12.en.md)
  - [Lua 5.4.8, section 6.5](lua-54-12.en.md#section-1)

- [6.6 - Table Manipulation](lua-54-13.en.md)
  - [Lua 5.4.8, section 6.6](lua-54-13.en.md#section-1)

- [6.7 - Mathematical Functions](lua-54-14.en.md)
  - [Lua 5.4.8, section 6.7](lua-54-14.en.md#section-1)

## Copyright and license

Lua 5.4 Reference Manual, by Roberto Ierusalimschy, Luiz Henrique de Figueiredo and Waldemar Celes. Copyright (C) 2020-2025 Lua.org, PUC-Rio.

Lua 5.4.8

Copyright (C) 1994-2025 Lua.org, PUC-Rio. Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
