#!/usr/bin/env python3
"""usage: check_crosssection.py DIR QUCSATOR
Simulates the components from test_crosssection and compares them with the
values that the dialog showed (example*.sch, example*.txt)."""
import cmath
import glob
import math
import os
import re
import subprocess
import sys

folder, qucsator = sys.argv[1:]
bad = 0


def simulate(line, ports, name):
    net = "".join('Pac:P%d %s gnd Num="%d" Z="50 Ohm" P="0 dBm" f="1 GHz"\n' %
                  (i + 1, p, i + 1) for i, p in enumerate(ports))
    net += line + ('.SP:SP1 Type="lin" Start="1 GHz" Stop="2 GHz" Points="2" '
                   'Noise="no" NoiseIP="1" NoiseOP="2"\n')
    open(name + ".net", "w").write(net)
    subprocess.run([qucsator, "-i", name + ".net", "-o", name + ".dat"],
                   check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    data = open(name + ".dat").read()

    def s(i, k):
        v = re.search(r"<dep S\[%d,%d\][^>]*>\s*(\S+)" % (i, k), data)[1]
        return complex(re.sub(r"([+-])j(.*)", r"\1\2j", v))
    return s


def line_values(s11, s21):
    a = ((1 + s11) * (1 - s11) + s21**2) / (2 * s21)
    b = 50 * ((1 + s11)**2 - s21**2) / (2 * s21)
    c = ((1 - s11)**2 - s21**2) / (2 * s21) / 50
    g = cmath.acosh(a)
    return (abs(cmath.sqrt(b / c)), abs(math.degrees(g.imag)),
            100 * 20 / math.log(10) * abs(g.real))  # 10 mm -> dB/m


names = sorted(glob.glob(os.path.join(folder, "example?.sch")))
for name in names:
    text = open(name).read()
    kind = re.search(r"<(C?TLIN) ", text)[1]
    prop = re.findall(r'"([^"]*)" [01]', text)
    html = open(name[:-3] + "txt").read()

    def shown(what, column):
        row = re.search(what + r"</td>(.*?)</tr>", html)[1]
        return float(re.findall(r"&nbsp;([-+.e\d]+)", row)[column])

    if kind == "TLIN":
        s = simulate('TLIN:L1 a b Z="%s" L="%s" Alpha="%s" Temp="%s"\n' %
                     tuple(prop), "ab", name[:-4])
        modes = [line_values(s(1, 1), s(2, 1))]
    else:
        s = simulate('CTLIN:L1 a b c d Ze="%s" Zo="%s" L="%s" Ere="%s" '
                     'Ero="%s" Ae="%s" Ao="%s" Temp="%s"\n' % tuple(prop),
                     "abcd", name[:-4])
        # terminals: 1 and 2 are one line, 4 and 3 the other one
        modes = [line_values(s(1, 1) + k * s(4, 1), s(2, 1) + k * s(3, 1))
                 for k in (1, -1)]
    for i, (z, angle, loss) in enumerate(modes):
        want = (shown("Impedance", i), shown("Electrical Length", i),
                shown("Conductor Losses", i) + shown("Dielectric Losses", i))
        ok = all(abs(x - y) < 2e-3 * y for x, y in zip((z, angle, loss), want))
        bad += not ok
        print("%s %s %-5s Z = %.3f Ohm, %.3f deg, %.4f dB/m" %
              ("OK  " if ok else "FAIL", os.path.basename(name), kind, z,
               angle, loss))
print("%d components simulated, failures: %d" % (len(names), bad))
sys.exit(bad != 0 or not names)
