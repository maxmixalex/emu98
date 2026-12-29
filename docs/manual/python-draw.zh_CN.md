# 6. 绘制测量结果

[CASIO Python](python.zh_CN.md) » [Python 教程](python-tutorial.zh_CN.md) » 6. 绘制测量结果  |  [上一页](python-functions.zh_CN.md)  |  [下一页](python-using.zh_CN.md)

## 6.1. 选择比例尺

黑白屏有 128 列、64 行，原点在左上角。用第 32 行表示 1 000 毫秒。每超过 2 毫秒，位置就上移一行。先算出 `(ms - 1000) // 2`，再从 32 中减去这个偏移量。

```python
import casioplot as cp

values = [1010, 945, 1020, 970]
cp.clear_screen()
for x in range(0, 128, 4):
    cp.set_pixel(x, 32)
for i in range(len(values)):
    x = 16 + 30 * i
    y = 32 - (values[i] - 1000) // 2
    for dx in [-1, 0, 1]:
        cp.set_pixel(x + dx, y)
cp.show_screen()
```

四个标记的中心分别在 `(16, 27)`、`(46, 60)`、`(76, 22)`、`(106, 47)`。第二个读数偏离基线最多。注意负数整除的方向，`-55 // 2` 为 `-28`。

## 6.2. 检查显示范围

将 945 改为 900 后，第二个标记消失。算出的行号 82 超过屏幕下边界。`set_pixel` 会忽略越界写入。改用每行 4 毫秒后，标记出现在第 57 行。参见[坐标变换](python-transform.zh_CN.md)。

## 6.3. 练习

用 `draw_string` 在图上方写出样本数。增加第五个读数，重新计算横坐标间距，使每个标记都完整地显示。
