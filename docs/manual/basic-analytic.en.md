# Trigonometric, hyperbolic and complex functions

The real examples below use an fx-9860GII 2.11 or fx-9860GIII 3.50. Inverse trigonometric results and angles in coordinate conversions use the selected angle unit. Hyperbolic functions take real arguments without angle conversion. A domain error in real mode causes Ma ERROR. Angle and complex mode changes made by these programs persist after execution.

## sin⁻¹

`sin⁻¹ x`

Return the principal inverse sine in the range from -90° to 90° or its equivalent. The real argument must lie in [-1,1]. The example gives 30 degrees.

```basic
Deg:sin⁻¹ 0.5◢
```

## cos⁻¹

`cos⁻¹ x`

Return the inverse cosine between zero and half a turn. The magnitude of the real argument cannot exceed 1. The example gives 60 degrees.

```basic
Deg:cos⁻¹ 0.5◢
```

## tan⁻¹

`tan⁻¹ x`

Return the principal angle with tangent x. A ratio alone cannot distinguish opposite directions. Use Pol to preserve the quadrant.

```basic
Deg:tan⁻¹ 1◢
```

## sinh

`sinh x`

Return the hyperbolic sine, half the difference between the exponentials of x and -x. Large magnitudes can overflow.

```basic
sinh 0◢
```

## cosh

`cosh x`

Return the hyperbolic cosine, at least 1 on the real line. Opposite inputs have the same result. Large inputs can overflow.

```basic
cosh 0◢
```

## tanh

`tanh x`

Return the hyperbolic tangent. The exact real value is between -1 and 1, although the display can round a value to an endpoint.

```basic
tanh 0◢
```

## sinh⁻¹

`sinh⁻¹ x`

Return the inverse hyperbolic sine. Zero and negative real arguments are valid.

```basic
sinh⁻¹ (sinh 1)◢
```

## cosh⁻¹

`cosh⁻¹ x`

Return the nonnegative inverse hyperbolic cosine. A real argument must be at least 1. The endpoint gives zero.

```basic
cosh⁻¹ 1◢
```

## tanh⁻¹

`tanh⁻¹ x`

Return the inverse hyperbolic tangent. A real x must lie strictly between -1 and 1. Neither endpoint is valid.

```basic
tanh⁻¹ 0.5◢
```

## Pol

`Pol(x,y)`

Convert Cartesian components to radius and argument. The result here has radius 5 and angle about 53.1301 degrees. A point at the origin cannot specify a direction.

```basic
Deg:Pol(3,4)◢
```

## Rec

`Rec(r,angle)`

Convert radius and angle to x and y coordinates. The example lies on the positive y axis. Select Rad before supplying angles in radians.

```basic
Deg:Rec(5,90)◢
```

## Real

`Real`

Select real results. Takes no arguments and has no return value. Operations outside the real domain can fail in this mode.

```basic
Real:√9◢
```

## a+bi

`a+bⅈ`

Select rectangular complex results without producing a value. The imaginary unit has its own token in the complex menu. The example gives the imaginary unit.

```basic
a+bⅈ:√(-1)◢
```

## ReP

`ReP z`

Return the real part of a complex number, zero for a purely imaginary number. The argument is unchanged.

```basic
a+bⅈ:ReP (3+4ⅈ)◢
```

## ImP

`ImP z`

Return the real coefficient of the imaginary part, 4 in the example and zero for a real argument.

```basic
a+bⅈ:ImP (3+4ⅈ)◢
```

## Arg

`Arg z`

Return the principal argument of a nonzero complex number in the selected angle unit. The example gives 45 degrees.

```basic
Deg:a+bⅈ:Arg (1+ⅈ)◢
```

## Conjg

`Conjg z`

Return the conjugate with unchanged real part and opposite imaginary part. A real number is its own conjugate.

```basic
a+bⅈ:Conjg (3+4ⅈ)◢
```
