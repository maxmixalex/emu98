# E98MACRO BASIC 键盘宏

打开 **工具 → 键盘宏 → 管理键盘宏**，新建或复制一个宏。切换到 **编辑器** 输入脚本，保存为 UTF-8 编码的 **.e98macro** 文件。重放时，工具栏右侧显示当前源码行。单击旁边的停止按钮可终止重放并释放按键。

## 试写一个宏

在计算器上打开 RUN 或 RUN-MAT。以下脚本在开机时依次按下 2、加号、3 和 EXE。

```basic
IF IsOn() THEN
    TAP 2 + 3 EXE
END IF
```

## 按键与等待

**TAP** 依次点按按键。**PRESS** 同时按住一组按键，**RELEASE** 松开指定按键，**RELEASE ALL** 松开宏按住的全部按键。结束前须松开所有按键。

**WAIT** 按仿真时钟等待。**HOLD** 将按住、等待、松开合成一步。例如 **HOLD SHIFT FOR 0.25s** 会按住 SHIFT 250 毫秒。时间默认以毫秒为单位，也可以加 ms 或 s。每次最多等待 600 秒。

**RESTART** 只能作为第一条执行的指令。确认后会保留虚拟闪存、清除易失性内存并重启计算器。

## 读取 ROM 与运行状态

用 **IF** 和 **THEN** 开始条件块，可用 **ELSE** 指定另一种情况，最后写 **END IF**。下面的代码在有 SD 卡插槽的 SH3 机型上点按 MENU，在其他机型上点按 EXIT。

```basic
IF CpuArch() = "SH3" AND HasSD() THEN
    TAP MENU
ELSE
    TAP EXIT
END IF
```

**IsOn()** 表示计算器已开机，**ExamMode()** 表示处于考试模式。**HasSD()** 表示检测到 SD 卡插槽。插槽信息未知时也返回 FALSE。

**RomSeries()** 返回系列名，例如 "GII" 或 "GIII"。**RomId()** 返回 ROM 的硬件标识。**OsVersion()** 返回系统版本。这几个函数都返回文本，未知时返回空字符串。

**CpuArch()** 返回 "SH3" 或 "SH4A"。**CpuModel()** 返回处理器型号。**RamBytes()** 和 **FlashBytes()** 分别返回以字节为单位的内存和闪存容量。

条件支持 TRUE、FALSE、括号、比较运算符 =、<>、<、>、<=、>= 和逻辑运算符 NOT、AND、OR。字符串用双引号括起，比较时不区分大小写。

## 循环、函数与注释

**REPEAT 3** 到 **NEXT** 之间的指令执行三遍。省略次数将一直循环，直到手动停止。循环体应按键或等待。重放时按需执行循环，预览只显示有限的步骤。

```basic
' 逐次点按方向键
FUNCTION Move(k AS Key, n AS Integer)
    REPEAT n
        TAP k
        WAIT 150ms
    NEXT
END FUNCTION
CALL Move(RIGHT, 3)
```

用 **FUNCTION** 定义函数，**CALL** 调用函数。可以先调用后定义。参数类型可省略，支持 Key、Duration、Integer、String 和 Boolean。函数不能递归调用。单引号后的文字是注释，也可用 REM 开始一行注释。
