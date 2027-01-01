# 设备与串口

这些命令由计算器固件执行。Send 和 Receive 需要支持相应协议的外设。38k 系列使用三针串口，发送与接收双方须事先约定数据格式。

## Send

`Send(data)`　命令，无返回值　fx-9860GII / fx-9860GIII

向连接的外设传出数值变量、整个列表或整个矩阵。不能单独指定矩阵或列表中的一个元素。对端必须支持此协议。

```basic
12->A:Send(A)
```

## Receive

`Receive(target)`　命令，无返回值　fx-9860GII / fx-9860GIII

从外设读取数据并覆盖目标变量、列表或矩阵。不能把表达式或单个列表元素用作接收目标。

```basic
Receive(A):A◢
```

## OpenComport38k

`OpenComport38k`　命令，无返回值　fx-9860GII / fx-9860GIII

为 38k 操作打开三针端口。命令不接收参数。传输结束后用 CloseComport38k 关闭。

```basic
OpenComport38k:CloseComport38k
```

## Send38k

`Send38k expression`　命令，无返回值　fx-9860GII / fx-9860GIII

在打开端口后以约 38 kbps 发送表达式的值。未连接线缆时程序仍可继续，不能据此判定接收成功。

```basic
OpenComport38k:Send38k 42:CloseComport38k
```

## Receive38k

`Receive38k target`　命令，无返回值　fx-9860GII / fx-9860GIII

在打开端口后接收数据，写入变量或列表。目标须可写。未接线时程序可能继续而未收到数据。

```basic
OpenComport38k:Receive38k A:CloseComport38k
```

## CloseComport38k

`CloseComport38k`　命令，无返回值　fx-9860GII / fx-9860GIII

关闭三针端口。无参数。下一次 38k 传输前必须重新打开。

```basic
OpenComport38k:CloseComport38k
```
