# 3. 时间与等待语句

```text
wait_stmt ::= "WAIT" duration
duration  ::= digits "ms" | digits ["." fraction] "s"
digits    ::= digit+
fraction  ::= digit [digit [digit]]
```

## WAIT

`WAIT duration`

暂停发送新按键。已经排队的点按仍可完成。计时依据仿真时间，在相同速度下改变宿主电脑的性能不会改变文件中的延迟值。暂停仿真也会暂停计时。

| 参数 | 单位与格式 | 范围 |
| --- | --- | --- |
| `WAIT` | 整数毫秒或秒 | 0 至 600 000 ms |
| [HOLD](macro-02-keys.zh_CN.md#hold) | 格式同上 | 1 至 600 000 ms |

## 时间字面量

秒数最多写三位小数。小数点前至少一位数字，单位紧接数字。`WAIT 0ms` 不等待界面就绪。

| 输入 | 解析结果 |
| --- | --- |
| `2.45s`　`2450ms` | 同为 2 450 ms |
| `.5s`　`5 ms`　`1e3ms` | 格式错误，可改为 `0.5s`、`5ms`、`1s` |
| `0.0004s` | 超过三位小数，拒绝执行 |

## 执行顺序

```basic
HOLD RIGHT FOR 300ms
WAIT 0.2s
TAP EXE
```

以按下 RIGHT 为起点，在 300 ms 时释放，至 500 ms 才提交 EXE。若菜单还在切换，应在触发切换的指令之后增加等待。

[目录](macro.zh_CN.md)　[‹ 按键语句](macro-02-keys.zh_CN.md)　[条件语句 ›](macro-04-branches.zh_CN.md)
