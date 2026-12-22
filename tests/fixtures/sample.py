#!/usr/bin/env python3
"""Sample module for ccat tests."""

from dataclasses import dataclass


@dataclass
class Point:
    x: float
    y: float

    def norm(self) -> float:
        # Euclidean norm
        return (self.x ** 2 + self.y ** 2) ** 0.5


def main() -> None:
    p = Point(3.0, 4.0)
    values = [n * 2 for n in range(5)]
    print(f"norm={p.norm():.2f}", values, None, True)


if __name__ == "__main__":
    main()
