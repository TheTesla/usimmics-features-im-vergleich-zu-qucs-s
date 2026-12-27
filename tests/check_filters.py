#!/usr/bin/env python3
"""Simulates the schematics of test_filters and compares with theory.

The files *_t.sch are the ones being pasted into Qucs-S (paste_schematics).

usage: check_filters.py DIR QUCS_S QUCSATOR
"""
import glob
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np

folder, qucs, qucsator = map(os.path.abspath, sys.argv[1:4])
VERBOSE = "-v" in sys.argv


def simulate(sch):
    base = sch[:-4]
    for cmd in ([qucs, "-n", "-i", base + "_t.sch", "-o", base + ".net"],
                [qucsator, "-i", base + ".net", "-o", base + ".dat"]):
        subprocess.run(cmd, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, timeout=10)
    if not os.path.exists(base + ".dat"):
        raise RuntimeError("simulation failed: " + base)
    data = {}
    for m in re.finditer(r"<(?:in)?dep (\S+)[^>]*>\n(.*?)</", open(base + ".dat").read(), re.S):
        data[m[1]] = np.array([complex(x.replace("+j", "+").replace("-j", "-") + "j")
                               if "j" in x else complex(x) for x in m[2].split()])
    return data


def legendre(n, x):
    p = {2: [1, 0, 0], 3: [3, -3, 1, 0], 4: [6, -8, 3, 0, 0],
         5: [20, -40, 28, -8, 1, 0],
         7: [175, -525, 615, -355, 105, -15, 1, 0]}
    if n in p:
        return np.polyval(p[n], x)
    k = (n - 1) // 2  # Papoulis, odd order
    P = np.polynomial.legendre.Legendre
    v = P([(2 * i + 1) / (np.sqrt(2) * (k + 1)) for i in range(k + 1)])
    w = (v * v).integ(lbnd=-1)
    return w(2 * x - 1)


def cheb(n, x):
    return np.where(x > 1, np.cosh(n * np.arccosh(np.maximum(x, 1))),
                    np.cos(n * np.arccos(np.clip(x, -1, 1))))


def loss(kind, n, w, th, ripple):
    """1/|S21|^2 - 1 of the low-pass prototype, w is normalized"""
    e2 = 10**(ripple / 10) - 1
    if kind == "Butterworth":
        return w**(2 * n)
    if kind == "Legendre":
        return legendre(n, w * w)
    if kind == "Chebyshev":
        return e2 * cheb(n, w)**2
    if kind == "Inverse-Chebyshev":
        return e2 * (cheb(n, 1 / th) / cheb(n, 1 / (w * th)))**2
    return None


def check(sch):
    name = os.path.basename(sch)[:-4]
    kind, cls, real, n, stop, ripple = name.split("_")
    n, stop, ripple = int(n), float(stop), float(ripple)
    d = simulate(sch)
    f = d["frequency"].real / 1e9
    s = lambda i, k: np.abs(d["S[%d,%d]" % (i, k)])
    bp = np.abs(f - stop / f) / (stop - 1)
    if cls in ("Diplexer", "Triplexer"):
        at = lambda i, x: 20 * np.log10(np.interp(x, f, s(i, 1)))
        power = sum(s(i, 1)**2 for i in range(1, 4 + (cls == "Triplexer")))
        r = 20 * np.log10(s(1, 1).max())
        ok = abs(power - 1).max() < 1e-6 and abs(at(2, 1) + 3.01) < 0.6
        limit = -60 if (kind, cls) == ("Butterworth", "Diplexer") else -8
        return ok and r < limit, name, "crossover %.2f/%.2f dB, max S11 %.1f dB" % (
            at(2, 1), at(4 if cls == "Triplexer" else 3, 1), r)
    if real.startswith("Coupled"):
        x = np.abs(f - stop / f) / (stop - 1)
        S21 = 20 * np.log10(s(2, 1))
        if kind == "Bessel":
            edge = [np.interp(v, f, S21) for v in (1, stop)]
            return all(abs(e - S21.max() + 3) < 1 for e in edge), name, \
                "edges %.2f / %.2f dB, max %.2f" % (*edge, S21.max())
        want = -10 * np.log10(1 + loss(kind, n, x, 0, ripple))
        m = want > -20
        err = np.abs(S21 - want)[m].max()
        return err < 1.5, name, "max. error down to -20 dB: %.2f dB" % err
    fs, th = 3.0, 1 / 3
    if cls == "High-pass":
        w = 1 / f
    elif cls == "Band-pass":
        w, th = bp, (stop - 1) / (fs - stop / fs)
    elif cls == "Band-stop":
        th = (stop - 1) / (fs - stop / fs)
        w = 1 / np.maximum(bp, 1e-12)
        if kind == "Inverse-Chebyshev":
            w = w / th
    else:
        w = f
    if kind == "Cauer":
        S21 = 20 * np.log10(s(2, 1))
        c = {"Low-pass": [1], "High-pass": [1], "Band-pass": [1, stop],
             "Band-stop": [fs, stop / fs]}[cls]
        e = [np.interp(v, f, S21) for v in c]
        return True, name, "info: S21 at edges " + " ".join("%.3f" % v for v in e)
    if kind == "Bessel":
        S21 = 20 * np.log10(s(2, 1))
        if cls in ("Band-pass", "Band-stop"):
            e = [np.interp(v, f, S21) for v in (1, stop)]
        else:
            e = [np.interp(1, f, S21)]
        return max(abs(v + 3) for v in e) < 0.1, name, \
            "S21 at edges " + " ".join("%.3f dB" % v for v in e)
    if kind == "Chebyshev" and cls in ("Low-pass", "High-pass"):
        # corner frequency is the 3dB frequency
        w = w * np.cosh(np.arccosh(1 / np.sqrt(10**(ripple / 10) - 1)) / n)
    want = 1 / np.sqrt(1 + loss(kind, n, w, th, ripple))
    err = np.abs(s(2, 1) - want).max()
    return err < 3e-3, name, "max. error of |S21| %.1e" % err


def safe_check(sch):
    try:
        return check(sch)
    except (KeyError, RuntimeError) as e:
        return False, os.path.basename(sch)[:-4], "simulation failed: %s" % e


def main():
    files = [f for f in sorted(glob.glob(folder + "/*.sch")) if not f.endswith("_t.sch")]
    bad = 0
    with ThreadPoolExecutor(4) as pool:
        for ok, name, text in pool.map(safe_check, files):
            bad += not ok
            if VERBOSE or not ok or "plexer" in name or "Coupled" in name:
                print("OK  " if ok else "FAIL", name, text)
    print("%d schematics, failures: %d" % (len(files), bad))
    return bad


sys.exit(main() > 0 if __name__ == "__main__" else 0)
