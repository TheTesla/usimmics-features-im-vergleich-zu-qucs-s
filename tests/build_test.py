#!/usr/bin/env python3
"""Builds a test against the object files of an existing Qucs-S build.

usage: build_test.py BUILD_DIR TARGET TEST.cpp OUTPUT
TARGET is qucs/qucs-s or qucs-transcalc/qucs-strans. Needs the Ninja generator.
The original main() gets renamed, everything else is the real program.
"""
import json
import os
import shlex
import subprocess
import sys

build, target, test, output = sys.argv[1:5]
build, test, output = map(os.path.abspath, (build, test, output))
folder = os.path.dirname(target)

with open(os.path.join(build, "compile_commands.json")) as f:
    entry = next(e for e in json.load(f)
                 if e["file"].endswith("/" + folder + "/main.cpp"))
command = shlex.split(entry["command"])
command = command[:command.index("-o")] + ["-w", "-I" + os.path.dirname(entry["file"])]


def compile_file(source, obj, extra=()):
    subprocess.run(command + [*extra, "-o", obj, "-c", source],
                   cwd=entry["directory"], check=True)


compile_file(entry["file"], output + "_main.o", ["-Dmain=original_main"])
compile_file(test, output + "_test.o")

commands = subprocess.run(["ninja", "-C", build, "-t", "commands", target],
                          capture_output=True, text=True, check=True).stdout
link = [a for a in shlex.split(commands.strip().splitlines()[-1])
        if a not in (":", "&&")]
main_obj = next(i for i, a in enumerate(link) if a.endswith(".dir/main.cpp.o"))
link[main_obj:main_obj + 1] = [output + "_main.o", output + "_test.o"]
link[link.index("-o") + 1] = output
subprocess.run(link, cwd=build, check=True)
