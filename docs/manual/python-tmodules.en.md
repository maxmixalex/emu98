# 7. Modules

A useful function soon finds its way into more than one program. Copying the definition is easy enough, but improving the algorithm then involves finding every copy. Python lets us keep the definitions in a file and use `import` to get at the objects defined there from other programs. Such a file is called a module.

<a id="section-1"></a>

## 7.1. A first module

A surveyor records distances and bearings from a fixed point to a series of landmarks. Bearings are measured clockwise from north, so east has a bearing of 90 degrees. Converting a reading into displacements to the east and north is useful in several plotting programs. Save this listing as `survey.py`.

```python
import math

def offset(distance, bearing):
    a = bearing * math.pi / 180
    east = distance * math.sin(a)
    north = distance * math.cos(a)
    return east, north
```

The file has no statements for reading or displaying data. This is natural, since we do not yet know which program will use it. The two expressions separated by a comma in the `return` statement form a tuple. The caller only needs to know that the angle is in degrees and the result gives the eastern and northern components in that order. Converting to radians is a detail the module can keep to itself.

Create `map1.py` in the same directory and run it from the file list.

```python
import survey

for angle in [0, 30, 60, 90]:
    x, y = survey.offset(10, angle)
    print(angle, "{:.2f} {:.2f}".format(x, y))
```

At 30 degrees the components are about 5.00 and 8.66. At 60 degrees they change places. We write `survey.offset` because `import survey` adds just the name `survey` to this program. A name after the dot belongs to the module. Likewise, the `import math` in `survey.py` defines `math` in that module.

<a id="section-2"></a>

## 7.2. Where names come from

For a function used frequently in a program, it can be convenient to import the name directly or give it a shorter name at import time. This example uses the same `survey.py`.

```python
from survey import offset as move

x, y = move(20, 30)
print("{:.1f}".format(x))
```

The alias is local to the importing program. Another program can still write `import survey` and use `survey.offset` as usual. Keeping the module name is often clearer when a program uses another function of the same name. Seeing `survey.offset` saves a trip back to the top of the file to discover its origin.

<a id="section-3"></a>

## 7.3. What happens on import

When the interpreter first loads a module, it executes the statements at file level from beginning to end. In `survey.py` these import `math` and create a function object. If the file ended with `print(offset(10, 30))` the line would produce output on import even if all we wanted was the function definition. Keeping interaction with the user in a separate file lets us reuse this module in the SHELL and in other programs.

Press [[key:F4]] (SHELL) in the current directory to import this module interactively. The function `dir` lists names supplied by an object. The list can be long. If you know what you are looking for, ask about a particular name with `in`.

```text
>>> import survey
>>> "offset" in dir(survey)
True
>>> survey.offset(10, 0)
(0.0, 10.0)
```

<a id="section-4"></a>

## 7.4. File and module names

Leave off `.py` when importing. What remains must be usable as a Python name, so it cannot begin with a digit. Avoid the names of built-in modules such as `math` and `random`. Files whose names differ only in case cannot coexist in one calculator directory. A name of up to eight letters and digits, starting with a letter, works well in both editors.

A SHELL session can reuse a module that has already been loaded. After editing a module, save it, leave the SHELL and start a new session from the directory containing the file. For how Emu98 finds and sends the files, see [file transfer and deployment](python-transfer.en.md).

Some modules contain only data. If `readings.py` holds a large table, importing just one constant from it still executes the whole source file on first import and constructs the table. If some calculations never need the table, a separate file allows the function that needs it to defer its import until then.
