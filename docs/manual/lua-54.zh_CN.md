# Lua 5.4 参考手册

以下各节收录 Emu98 随附的 Lua 5.4.8 官方参考手册英文原文。节号沿用原书，保留对原书其他章节的引用。各页开头的中文说明介绍该节在脚本环境中的用法。

> [!NOTE]
> 脚本可用基本函数以及 math、string、utf8、table。未提供协程、模块加载、文件、系统和调试库。下文的代码片段包括语法产生式和等价变换，完整示例见脚本教程。

- [2.1 - 值与类型](lua-54-01.zh_CN.md)
  - [Values and Types](lua-54-01.zh_CN.md#section-1)

- [2.2 - 环境与全局环境](lua-54-02.zh_CN.md)
  - [Environments and the Global Environment](lua-54-02.zh_CN.md#section-1)

- [2.3 - 错误处理](lua-54-03.zh_CN.md)
  - [Error Handling](lua-54-03.zh_CN.md#section-1)

- [2.4 - 元表与元方法](lua-54-04.zh_CN.md)
  - [Metatables and Metamethods](lua-54-04.zh_CN.md#section-1)

- [3.1 - 词法约定](lua-54-05.zh_CN.md)
  - [Lexical Conventions](lua-54-05.zh_CN.md#section-1)

- [3.2 - 变量](lua-54-06.zh_CN.md)
  - [Variables](lua-54-06.zh_CN.md#section-1)

- [3.3 - 语句](lua-54-07.zh_CN.md)
  - [Statements](lua-54-07.zh_CN.md#section-1)
  - [3.3.1 - Blocks](lua-54-07.zh_CN.md#section-2)
  - [3.3.2 - Chunks](lua-54-07.zh_CN.md#section-3)
  - [3.3.3 - Assignment](lua-54-07.zh_CN.md#section-4)
  - [3.3.4 - Control Structures](lua-54-07.zh_CN.md#section-5)
  - [3.3.5 - For Statement](lua-54-07.zh_CN.md#section-6)
  - [The numerical for loop](lua-54-07.zh_CN.md#section-7)
  - [The generic for loop](lua-54-07.zh_CN.md#section-8)
  - [3.3.6 - Function Calls as Statements](lua-54-07.zh_CN.md#section-9)
  - [3.3.7 - Local Declarations](lua-54-07.zh_CN.md#section-10)
  - [3.3.8 - To-be-closed Variables](lua-54-07.zh_CN.md#section-11)

- [3.4 - 表达式](lua-54-08.zh_CN.md)
  - [Expressions](lua-54-08.zh_CN.md#section-1)
  - [3.4.1 - Arithmetic Operators](lua-54-08.zh_CN.md#section-2)
  - [3.4.2 - Bitwise Operators](lua-54-08.zh_CN.md#section-3)
  - [3.4.3 - Coercions and Conversions](lua-54-08.zh_CN.md#section-4)
  - [3.4.4 - Relational Operators](lua-54-08.zh_CN.md#section-5)
  - [3.4.5 - Logical Operators](lua-54-08.zh_CN.md#section-6)
  - [3.4.6 - Concatenation](lua-54-08.zh_CN.md#section-7)
  - [3.4.7 - The Length Operator](lua-54-08.zh_CN.md#section-8)
  - [3.4.8 - Precedence](lua-54-08.zh_CN.md#section-9)
  - [3.4.9 - Table Constructors](lua-54-08.zh_CN.md#section-10)
  - [3.4.10 - Function Calls](lua-54-08.zh_CN.md#section-11)
  - [3.4.11 - Function Definitions](lua-54-08.zh_CN.md#section-12)
  - [3.4.12 - Lists of expressions, multiple results, and adjustment](lua-54-08.zh_CN.md#section-13)

- [3.5 - 可见性规则](lua-54-09.zh_CN.md)
  - [Visibility Rules](lua-54-09.zh_CN.md#section-1)

- [6.1 - 基本函数](lua-54-10.zh_CN.md)
  - [Basic Functions](lua-54-10.zh_CN.md#section-1)

- [6.4 - 字符串处理](lua-54-11.zh_CN.md)
  - [String Manipulation](lua-54-11.zh_CN.md#section-1)
  - [6.4.1 - Patterns](lua-54-11.zh_CN.md#section-18)
  - [6.4.2 - Format Strings for Pack and Unpack](lua-54-11.zh_CN.md#section-24)

- [6.5 - UTF-8 支持](lua-54-12.zh_CN.md)
  - [UTF-8 Support](lua-54-12.zh_CN.md#section-1)

- [6.6 - 表操作](lua-54-13.zh_CN.md)
  - [Table Manipulation](lua-54-13.zh_CN.md#section-1)

- [6.7 - 数学函数](lua-54-14.zh_CN.md)
  - [Mathematical Functions](lua-54-14.zh_CN.md#section-1)

## 版权与许可

Lua 5.4 Reference Manual, by Roberto Ierusalimschy, Luiz Henrique de Figueiredo and Waldemar Celes. Copyright (C) 2020-2025 Lua.org, PUC-Rio.

Lua 5.4.8

Copyright (C) 1994-2025 Lua.org, PUC-Rio. Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
