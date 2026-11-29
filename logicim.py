#!/usr/bin/env python3
"""Build LogiCim (Release x64) and run it.

  ./logicim.py                  build, then run
  ./logicim.py run -- ARGS      build, then run it with these arguments
  ./logicim.py start [-- ...]   run it without building
  ./logicim.py build            configure and build only
  ./logicim.py rebuild          clean, then build
  ./logicim.py clean            remove what the build made (the folder and its CMake cache stay)

The build is in ../build/LogiCimRelease (the folder the website's decode check uses) and it
runs from LogiCim/LogiCim.  JOBS sets how many compiles run at once (default: every core).
"""

import argparse
import os
import subprocess
import sys

NAME = "LogiCim"
REPO = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(REPO, "LogiCim")
BUILD = os.path.normpath(os.path.join(REPO, "..", "build", "LogiCimRelease"))
TARGET = "LogiCim"
RUN_FOLDER = os.path.join(REPO, "LogiCim", "LogiCim")


def call(command):
    print("+ " + " ".join(command), flush=True)
    result = subprocess.run(command)
    if result.returncode != 0:
        sys.exit(result.returncode)


def configure():
    call(["cmake", "-S", SOURCE, "-B", BUILD, "-DCMAKE_BUILD_TYPE=Release"])


def build():
    configure()
    jobs = os.environ.get("JOBS", str(os.cpu_count() or 1))
    call(["cmake", "--build", BUILD, "--target", TARGET, "-j", jobs])


def clean():
    if os.path.exists(os.path.join(BUILD, "CMakeCache.txt")):
        call(["cmake", "--build", BUILD, "--target", "clean"])


def start(arguments):
    executable = os.path.join(BUILD, TARGET)
    if not os.access(executable, os.X_OK):
        sys.exit(f"{executable} isn't built: run '{sys.argv[0]} build' first.")
    os.chdir(RUN_FOLDER)
    print(f"+ cd {RUN_FOLDER} && {executable} {' '.join(arguments)}", flush=True)
    os.execv(executable, [executable] + arguments)


def main():
    parser = argparse.ArgumentParser(description=f"Build {NAME} (Release x64) and run it.",
                                     epilog="Arguments after -- are passed to the program.")
    parser.add_argument("command", nargs="?", default="run", choices=["run", "start", "build", "rebuild", "clean"])
    parser.add_argument("arguments", nargs=argparse.REMAINDER)
    options = parser.parse_args()
    arguments = options.arguments[1:] if options.arguments[:1] == ["--"] else options.arguments

    if options.command == "run":
        build()
        start(arguments)
    elif options.command == "start":
        start(arguments)
    elif options.command == "build":
        build()
    elif options.command == "rebuild":
        clean()
        build()
    elif options.command == "clean":
        clean()


if __name__ == "__main__":
    main()
