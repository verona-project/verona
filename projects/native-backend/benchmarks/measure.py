#!/usr/bin/env python3
"""Repeatable host compile, object-size, and runtime baseline for issue #28."""

import argparse
import pathlib
import statistics
import subprocess
import tempfile
import time


ROOT = pathlib.Path(__file__).resolve().parents[3]
SOURCE = pathlib.Path(__file__).with_name("scalar-loop.vrn")
DRIVER = pathlib.Path(__file__).with_name("driver.c")


def timed(command):
    start = time.perf_counter()
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    elapsed = time.perf_counter() - start
    if result.returncode != 0:
        raise RuntimeError(
            f"command failed ({result.returncode}): {' '.join(map(str, command))}\n"
            f"{result.stderr.decode(errors='replace')}"
        )
    return elapsed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=pathlib.Path, default=ROOT / "build/compiler/verona")
    parser.add_argument("--linker", default="clang", help="host C linker")
    parser.add_argument("--target", help="optional target triple for object-only measurement")
    parser.add_argument("--runs", type=int, default=7)
    parser.add_argument("--runtime-runs", type=int, default=20)
    parser.add_argument("--optimization", choices=("-O0", "-O1", "-O2", "-O3"), default="-O2")
    args = parser.parse_args()
    if args.runs < 1 or args.runtime_runs < 1:
        parser.error("run counts must be positive")

    compile_times = []
    with tempfile.TemporaryDirectory(prefix="verona-native-backend-") as temporary:
        work = pathlib.Path(temporary)
        obj = work / "scalar-loop.o"
        for _ in range(args.runs):
            command = [str(args.compiler), "compile", str(SOURCE), "--emit", "object",
                       "--output", str(obj), args.optimization]
            if args.target:
                command.extend(("--target", args.target))
            compile_times.append(timed(command))
        object_size = obj.stat().st_size
        print(f"compiler={args.compiler}")
        print(f"source={SOURCE.relative_to(ROOT)}")
        print(f"target={args.target or 'host default'}")
        print(f"optimization={args.optimization}")
        print(f"compile_runs={args.runs}")
        print(f"compile_median_seconds={statistics.median(compile_times):.6f}")
        print(f"compile_min_seconds={min(compile_times):.6f}")
        print(f"object_bytes={object_size}")

        if args.target:
            return
        executable = work / "scalar-loop"
        timed([args.linker, str(DRIVER), str(obj), "-o", str(executable)])
        runtime_times = [timed([str(executable)]) for _ in range(args.runtime_runs)]
        print(f"linker={args.linker}")
        print(f"runtime_runs={args.runtime_runs}")
        print(f"runtime_median_seconds={statistics.median(runtime_times):.6f}")
        print(f"runtime_min_seconds={min(runtime_times):.6f}")
        print(f"executable_bytes={executable.stat().st_size}")


if __name__ == "__main__":
    main()
