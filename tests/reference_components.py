#!/usr/bin/env python3
"""Independent reference values for the component designer.

- capacitors: method of moments in three dimensions, thin metal
- conical coil: Neumann integral along the real helix
"""
import numpy as np

E0 = 8.8541878128e-12


def grid(a, b, n):
    """n intervals between a and b, fine at the edges"""
    return a + (b - a) * 0.5 * (1 - np.cos(np.linspace(0, np.pi, n + 1)))


def panels(x, y):
    x0, y0 = np.meshgrid(x[:-1], y[:-1])
    x1, y1 = np.meshgrid(x[1:], y[1:])
    return np.stack([v.ravel() for v in (x0, x1, y0, y1)])


def potential(p, z):
    """integral of 1/r over every panel seen from the centre of each panel"""
    cx, cy = 0.5 * (p[0] + p[1]), 0.5 * (p[2] + p[3])
    total = 0
    for i, sx in ((0, -1), (1, 1)):
        for j, sy in ((2, -1), (3, 1)):
            u = p[i][None, :] - cx[:, None]
            v = p[j][None, :] - cy[:, None]
            r = np.sqrt(u * u + v * v + z * z)
            f = u * np.log(v + r) + v * np.log(u + r)
            if z:
                f = f - z * np.arctan(u * v / (z * r))
            total = total + sx * sy * f
    return total


def plate(w, l, h, er, n):
    p = panels(grid(0, w, n), grid(0, l, n))
    k = (er - 1) / (er + 1)
    a = potential(p, 0.0)
    for i in range(1, 80):
        a = a - (1 + k) * (-k)**(i - 1) * potential(p, 2 * i * h)
    a /= 2 * np.pi * E0 * (er + 1)
    area = (p[1] - p[0]) * (p[3] - p[2])
    return np.linalg.solve(a, np.ones(len(area))) @ area


def strips(w, l, g, er, n):
    p = np.concatenate([panels(grid(0, w, n), grid(0, l, n)),
                        panels(grid(w + g, 2 * w + g, n), grid(0, l, n))], 1)
    a = potential(p, 0.0) / (2 * np.pi * E0 * (er + 1))
    area = (p[1] - p[0]) * (p[3] - p[2])
    half = len(area) // 2
    v = np.where(np.arange(len(area)) < half, 0.5, -0.5)
    return (np.linalg.solve(a, v) * area)[:half].sum()


def coil(turns, d1, d2, length, wire, n):
    """Neumann integral, wire radius times exp(-1/4) as mean distance"""
    t = np.linspace(0, 1, n + 1)
    r = 0.5 * (d1 + (d2 - d1) * t)
    a = 2 * np.pi * turns * t
    x = np.stack([r * np.cos(a), r * np.sin(a), length * t], 1)
    ds = np.diff(x, axis=0)
    m = 0.5 * (x[1:] + x[:-1])
    gmd = 0.5 * wire * np.exp(-0.25)
    total = 0.0
    for i in range(0, n, 500):
        diff = m[i:i + 500, None, :] - m[None]
        dist = np.sqrt((diff**2).sum(2) + gmd**2)
        total += ((ds[i:i + 500] @ ds.T) / dist).sum()
    return 1e-7 * total


for n in (12, 24):
    print("n=%d: plate %.3f pF, strips %.3f pF" %
          (n, 1e12 * plate(10e-3, 20e-3, 1e-3, 9.8, n),
           1e12 * strips(10e-3, 20e-3, 1e-3, 9.8, n)))
print("cylindrical coil %.4f uH" % (1e6 * coil(20, 5e-3, 5e-3, 8e-3, 0.2e-3, 8000)))
print("conical coil     %.4f uH" % (1e6 * coil(20, 2e-3, 10e-3, 8e-3, 0.2e-3, 8000)))
