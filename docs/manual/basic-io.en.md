# Devices and serial I/O

These commands run in calculator firmware. Send and Receive require a compatible peripheral. The 38k operations use the three-pin serial port. Agree on a data format with the other endpoint first.

## Send

`Send(data)`　Statement, no return value　fx-9860GII / fx-9860GIII

Send a numeric variable, whole list or whole matrix to a compatible device. A single list or matrix element cannot be specified.

```basic
12->A:Send(A)
```

## Receive

`Receive(target)`　Statement, no return value　fx-9860GII / fx-9860GIII

Receive data into a variable, list or matrix, replacing its contents. An expression or individual list element cannot be the destination.

```basic
Receive(A):A◢
```

## OpenComport38k

`OpenComport38k`　Statement, no return value　fx-9860GII / fx-9860GIII

Open the three-pin port for 38k transfers. No parameters are accepted. Use CloseComport38k after the last transfer.

```basic
OpenComport38k:CloseComport38k
```

## Send38k

`Send38k expression`　Statement, no return value　fx-9860GII / fx-9860GIII

Send the value of an expression over the open port at about 38 kbps. Execution can continue with no cable connected, so completion does not establish receipt.

```basic
OpenComport38k:Send38k 42:CloseComport38k
```

## Receive38k

`Receive38k target`　Statement, no return value　fx-9860GII / fx-9860GIII

Receive into a writable variable or list on the open port. Execution may continue with no cable and no data received.

```basic
OpenComport38k:Receive38k A:CloseComport38k
```

## CloseComport38k

`CloseComport38k`　Statement, no return value　fx-9860GII / fx-9860GIII

Close the three-pin port. No arguments are accepted. Reopen it before another 38k transfer.

```basic
OpenComport38k:CloseComport38k
```
