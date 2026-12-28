#!/usr/bin/env python3
"""Documentation"""
from dataclasses import dataclass


@dataclass
class Point:
    x: int
    y: float = 0.5

    def text(self) -> str:
        # A comment
        return f"{self.x!r}: {self.y:.2f}" + 'plain'


def main():
    for number in range(0xFF):
        print(Point(number), None)
