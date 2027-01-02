"""Value types shared by the Python SDK and its JSON Lines adapter."""

from __future__ import annotations

import hashlib
import math
from dataclasses import dataclass

MAX_NS = 2**63 - 1


def _scale(ns: int, scalar: float, *, divide: bool = False) -> int:
    """Match Lua's integer fast path and binary64 ties-up rounding."""
    if type(scalar) not in (int, float) or scalar < 0 or (divide and scalar == 0):
        raise ValueError("Expected a nonnegative scalar and a nonzero divisor")
    if type(scalar) is int:
        if scalar > MAX_NS:
            raise ValueError("Duration scalar exceeds the signed 64-bit range")
        if not divide:
            return ns * scalar
        whole, rest = divmod(ns, scalar)
        return whole + int(2 * rest >= scalar)
    if not math.isfinite(scalar):
        raise ValueError("Expected a finite scalar")
    if scalar == 1:
        return ns
    result = ns / scalar if divide else ns * scalar
    if not math.isfinite(result) or result > MAX_NS:
        raise ValueError("Duration overflow")
    whole = math.floor(result)
    return whole + int(result - whole >= 0.5)


@dataclass(frozen=True, slots=True, order=True)
class Duration:
    """Nonnegative simulated time, rounded to nanoseconds at each operation."""

    nanoseconds: int

    def __post_init__(self) -> None:
        if type(self.nanoseconds) is not int or not 0 <= self.nanoseconds <= MAX_NS:
            raise ValueError("Expected 0..2^63-1 nanoseconds")

    @classmethod
    def ns(cls, value: float) -> Duration:
        return cls(_scale(1, value))

    @classmethod
    def us(cls, value: float) -> Duration:
        return cls(_scale(1_000, value))

    @classmethod
    def ms(cls, value: float) -> Duration:
        return cls(_scale(1_000_000, value))

    @classmethod
    def s(cls, value: float) -> Duration:
        return cls(_scale(1_000_000_000, value))

    @classmethod
    def min(cls, value: float) -> Duration:
        return cls(_scale(60_000_000_000, value))

    def __str__(self) -> str:
        return f"{self.nanoseconds}ns"

    def __add__(self, other: Duration) -> Duration:
        if not isinstance(other, Duration):
            return NotImplemented
        return Duration(self.nanoseconds + other.nanoseconds)

    def __sub__(self, other: Duration) -> Duration:
        if not isinstance(other, Duration):
            return NotImplemented
        return Duration(self.nanoseconds - other.nanoseconds)

    def __mul__(self, scalar: float) -> Duration:
        return Duration(_scale(self.nanoseconds, scalar))

    __rmul__ = __mul__

    def __truediv__(self, scalar: float) -> Duration:
        return Duration(_scale(self.nanoseconds, scalar, divide=True))


@dataclass(frozen=True, slots=True)
class ScriptLimits:
    """Resource budgets for one Lua invocation, including any guest restarts."""

    cycles: int = 10_000_000_000
    instructions: int = 10_000_000
    memory_bytes: int = 16 * 1024 * 1024
    output_bytes: int = 65536

    def __post_init__(self) -> None:
        for value in (self.cycles, self.instructions, self.memory_bytes, self.output_bytes):
            if type(value) is not int or not 0 <= value < 2**64:
                raise ValueError("Expected an unsigned 64-bit budget")
        if self.memory_bytes < 65536:
            raise ValueError("Lua needs a minimum of 64 KiB")

    def argument(self) -> str:
        return f"{self.cycles}:{self.instructions}:{self.memory_bytes}:{self.output_bytes}"


@dataclass(frozen=True, slots=True)
class ScreenCapture:
    """One immutable frame. Stride counts bytes per row, including padding."""

    width: int
    height: int
    stride: int
    format: str
    data: bytes

    def __post_init__(self) -> None:
        if len(self.data) != self.height * self.stride:
            raise ValueError("Invalid screen frame size")

    def pixel(self, x: int, y: int) -> int:
        if (
            type(x) is not int
            or type(y) is not int
            or not (0 <= x < self.width and 0 <= y < self.height)
        ):
            raise ValueError("Pixel coordinates outside the screen")
        if self.format != "mono1-msb":
            raise ValueError("Unsupported pixel format")
        return (self.data[y * self.stride + x // 8] >> (7 - x % 8)) & 1

    def hash(self) -> str:
        return hashlib.sha256(self.data).hexdigest()
