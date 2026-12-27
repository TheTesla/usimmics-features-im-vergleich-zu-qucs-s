#!/usr/bin/env python3
"""Independent finite difference solution for coupled lines (thin metal).

Prints even and odd mode impedance and effective permittivity. The error of
the edge singularity is proportional to the grid size and gets extrapolated.
"""
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.linalg import spsolve
from scipy.special import ellipk

ETA = 376.730313


def capacitance(n, er, odd, kind):
    """n: cells per 0.5 mm, sizes in mm: W=1, S=0.5, G=0.5, H=1"""
    d = 0.5 / n
    s2, w, g, h = 0.25, 1.0, 0.5, 1.0
    width = 10.0
    if kind == "strip":
        below, above = 0.5, 0.5
    elif kind == "back":
        below, above = h, 8.0
    else:
        below, above = 9.0, 8.0
    nx, ny = round(width / d) + 1, round((below + above) / d) + 1
    j0 = round(below / d)
    x = np.arange(nx) * d
    fixed = np.full((ny, nx), np.nan)
    fixed[0, :] = fixed[-1, :] = 0
    fixed[:, -1] = 0
    if odd:
        fixed[:, 0] = 0
    eps = 1e-9
    if kind != "strip":
        fixed[j0, x > s2 + w + g - eps] = 0
    fixed[j0, (x > s2 - eps) & (x < s2 + w + eps)] = 1

    cell = np.ones((ny - 1, nx - 1))
    top = j0
    if kind == "strip":
        cell[:] = er
    else:
        cell[top - round(h / d):top, :] = er
    # edge conductances from the adjacent cells
    pad = np.pad(cell, 1)
    gx = 0.5 * (pad[:-1, 1:-1] + pad[1:, 1:-1])
    gy = 0.5 * (pad[1:-1, :-1] + pad[1:-1, 1:])
    idx = np.arange(ny * nx).reshape(ny, nx)
    a = np.concatenate([idx[:, :-1].ravel(), idx[:-1, :].ravel()])
    b = np.concatenate([idx[:, 1:].ravel(), idx[1:, :].ravel()])
    c = np.concatenate([gx.ravel(), gy.ravel()])
    m = coo_matrix((np.concatenate([c, c, -c, -c]),
                    (np.concatenate([a, b, a, b]),
                     np.concatenate([a, b, b, a])))).tocsr()
    f = fixed.ravel()
    known = ~np.isnan(f)
    v = np.where(known, f, 0.0)
    rhs = -m[~known][:, known] @ v[known]
    v[~known] = spsolve(m[~known][:, ~known].tocsc(), rhs)
    return v @ (m @ v)


for kind in ("strip", "open", "back"):
    for odd in (False, True):
        c = [[capacitance(n, er, odd, kind) for n in (5, 10, 20)]
             for er in (1.0, 4.0)]
        # Richardson extrapolation, error is linear in grid size
        c0, c1 = (2 * v[2] - v[1] for v in c)
        print("%-6s %-4s Z0 = %8.3f  er_eff = %.4f" %
              (kind, "odd" if odd else "even", ETA / np.sqrt(c0 * c1),
               c1 / c0))

# Cohn, exact for thin strips
u, v = np.tanh(np.pi / 2), np.tanh(np.pi / 2 * 1.5)
for k, name in ((u * v, "even"), (u / v, "odd")):
    print("Cohn   %-4s Z0 = %8.3f" %
          (name, ETA / 8 * ellipk(1 - k * k) / ellipk(k * k)))
