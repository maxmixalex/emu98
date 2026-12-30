# 4. 控制流程

程序通常从上至下执行。`if` 让程序从几条路中选一条，`for` 和 `while` 则决定哪些语句要反复执行。三者的第一行都以冒号结尾，下一行开始向右缩进。处在同一层次的语句左边对齐。

<a id="section-1"></a>

## 4.1. if 语句

某个站台每隔 12 分钟发一班车。假定正点发车，从首班车发出起过了 29 分钟，到下一班还要等多久？余数 `29 % 12` 告诉我们上一班车已经开走 5 分钟。用间隔减去它就得到 7。余数为 0 时车恰好要开，此时我们把等待时间算作 0。

```python
elapsed = 29
if elapsed < 0:
    wait = -elapsed
elif elapsed % 12 == 0:
    wait = 0
else:
    wait = 12 - elapsed % 12
print(wait)
```

`elif` 是另一个附有条件的分支，可以有任意多个。这里先处理首班车尚未发出的情形。条件一旦成立，就执行相应的一组语句，跳过其余分支。末尾的 `else` 接纳前面没有处理的情况，也可以省略。比较是否相等要写两个等号，`wait = 0` 和 `wait == 0` 含义不同。

<a id="section-2"></a>

## 4.2. for 和 range

`for` 逐一取得序列中的元素。有时只知道起点、终点和间隔，没必要先写出一长串数字。内置函数 `range` 可以表示这样的等差数列。

```python
for minutes in range(0, 60, 12):
    print("08:{:02d}".format(minutes))
```

`range(0, 60, 12)` 从 0 开始，每次前进 12，在到达 60 以前停止。最晚的一班是 08:48。若要把下一小时的首班车也列出，可以对总分钟数用 `divmod(minutes, 60)` 拆出时和分。只给一个实参时起点为 0，步长为 1。`range(5)` 因而正好给出长度为 5 的列表的所有下标。

步长也可以为负数。`range(5, 0, -1)` 从 5 数到 1。若步长方向与上限所在方向相反，循环体一次也不执行。不能把步长写成零。

<a id="section-3"></a>

## 4.3. while 语句

有些数列在开始时还不知道要算多少项。把一张厚 0.1 毫米的纸反复对折，假定每折一次厚度加倍。下面计算厚度达到一米需要折几次。采用微米作单位，就能一直用整数计算。

```python
thickness = 100
folds = 0
while thickness < 1000000:
    thickness *= 2
    folds += 1
print(folds, thickness)
```

每次执行循环体之前都要判断条件，第一次也不例外。折 13 次时厚度是 819200 微米，还不够。再折一次达到 1638400 微米，条件变成假，程序显示 `14 1638400`。这里 `folds += 1` 使计数增加一，`thickness *= 2` 使厚度加倍。

<a id="section-4"></a>

## 4.4. 提前结束循环

到站时也许只关心最近一班不停运的车。找到它就可以用 `break` 退出循环。`continue` 只放弃当前这一轮余下的语句，接着处理下一个元素。

```python
arrival = 17
cancelled = [24, 36]
for minute in range(0, 60, 12):
    if minute in cancelled:
        continue
    if minute >= arrival:
        print("Wait", minute - arrival)
        break
else:
    print("No train this hour")
```

24 分和 36 分的两班车都停运了，所以下一班是 48 分，须等 31 分钟。`else` 与 `for` 对齐，属于循环。只有当数列用尽而没有执行 `break` 时，才会显示这一小时已无班车。把 `arrival` 改成 49 就会走到这里。搜索文件、求一个数的最小因子时也常用这种写法。

<a id="section-5"></a>

## 4.5. 条件如何组合

数值零、空字符串、空列表和 `None` 在条件中都当作假。`and` 和 `or` 从左向右求值，能决定结果时就停下。例如要从若干次测量中挑出周期接近一秒的那些，可以把两个界限写在同一个比较中。

```python
readings = [1010, 945, 1020, 970]
total = count = 0
for ms in readings:
    if 950 <= ms <= 1050:
        total += ms
        count += 1
if count and total / count >= 1000:
    print("At least a second")
```

参加平均的三个读数合计 3000 毫秒。倘若没有一个读数合适，`count` 就是零。由于 `and` 的左操作数已为假，除法根本不会执行。这种先后次序对程序的含义有影响。交换两项虽然不改变逻辑公式的真值，却可能导致除以零。
