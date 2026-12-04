# Current LLVM backend inventory and baseline

This is the issue #28 snapshot for [the native-backend project](README.md).
It records the existing compiler boundary that the Verona-owned backend must
replace, its regression coverage, and measurements from the available host.

## LLVM use in the compiler

| Area | Current implementation | Backend work that must preserve it |
| --- | --- | --- |
| Checked program lowering | `src/core.emit.vrn` lowers checked nodes and C-compatible exports through the LLVM C API. It creates typed values, functions, globals, blocks, branches, phi nodes, calls, loads/stores, aggregate insert/extract/GEPs, integer and floating arithmetic/comparisons/conversions, null checks, and runtime guard calls. | Equivalent operations and control flow in the backend IR and target lowering. |
| Type layout | `src/core.layout.vrn` maps Verona scalar, pointer, array, product, tuple, and sum types to LLVM types. | Data layout and aggregate layout must match the target ABI. |
| C ABI | `src/core.cabi.vrn` classifies arguments and returns, builds LLVM function signatures/attributes, and queries target ABI size, alignment, and field offsets. | Preserve the supported C ABI surface and C interoperability in both call directions. |
| Target selection | `src/core.configuration.vrn` and `src/core.target.vrn` resolve triples, architecture/platform reader features, CPU/features, LLVM target machines, pointer width, byte order, and data-layout strings. `src/core.cabi.vrn` queries ABI size, alignment, and struct element offsets. | Keep x86-64/AArch64 and Darwin/Linux selection; reject unsupported layouts and targets consistently. |
| Debug information | `src/core.emit.vrn` builds LLVM DI compile units, files, subprograms, lexical scopes, source locations, basic types, and variable records. `src/core.cli.vrn` can emit a Darwin dSYM. | Preserve source locations and supported source-level debug information. |
| Optimization | `src/core.optimize.vrn` performs Verona-level safe simplification before lowering. `src/core.inline.vrn` applies Verona inlining decisions. `src/core.cli.vrn` verifies before and after LLVM's new-pass-manager `default<O1>`, `default<O2>`, or `default<O3>` pipeline; `-O0` skips it. | Keep language-level optimization semantics; decide which LLVM pipeline effects move to Verona passes or backend optimizations. |
| Diagnostics and verification | `src/core.emit.vrn`, `src/core.cli.vrn`, and `src/core.diagnostic.vrn` install LLVM diagnostics, verify modules, own LLVM messages, capture LLVM stderr, and translate backend failures into Verona diagnostics. | Keep user-facing failures non-fatal and retain useful source locations and diagnostics. |
| Object emission | `src/core.cli.vrn` obtains an LLVM target machine and emits object files through `LLVMTargetMachineEmitToFile`. `emit-llvm` prints LLVM IR. | Replace object generation and decide whether the new boundary exposes another IR dump. |
| Final linking and archives | `src/core.link.vrn` prepares link arguments. `src/core.lld.vrn` calls the embedded LLD bridge in `src/lld-bridge.cpp`; that bridge uses LLD and LLVM's archive writer. `scripts/link-static-llvm.sh` supports static LLVM linking during bootstrap. | Distinguish code generation from final linking. Issue #24 keeps the platform linker as its initial final-link step; archive writing and the separate LLD proposal need coordination. |

The Verona LLVM C API wrapper is the `projects/llvm` submodule. Its `llvm.core`,
`llvm.target`, `llvm.enums`, and `llvm.passes` modules wrap LLVM 23. The compiler
build manifest (`verona.build`) links this wrapper and dynamically links LLVM;
it also statically links `verona-lld`. The Make build compiles the C++ LLD
bridge against LLD/LLVM headers and uses `llvm-config` and `llvm-ar`. The pinned
Nix shell in `flake.nix` supplies LLVM, Clang, LLD, Python, and the build tools.
LLVM is therefore both a build-time dependency and a compiler runtime
dependency today.

## Target and feature coverage

The compiler accepts 64-bit little-endian x86-64 and AArch64 (including the
`arm64` Darwin spelling) triples for Darwin and Linux. `tests/test_native.py`
contains `test_reader_features_and_cross_target_objects`, which checks reader
features, target triples, aggregate ABI shape, and object magic for:

| Target | Object format | Native run evidence in this checkout |
| --- | --- | --- |
| `x86_64-apple-darwin` | Mach-O | Cross-target object checks only |
| `arm64-apple-darwin` | Mach-O | Host is AArch64 Darwin; native build/runtime evidence is available |
| `x86_64-unknown-linux-gnu` | ELF | Cross-target object checks only |
| `aarch64-unknown-linux-gnu` | ELF | Cross-target object checks only |

`tests/compiler_contracts.json` records the same restriction: native
execution/bootstrap evidence is AArch64 Darwin; foreign targets have object
emission checks, not a native bootstrap certificate. The Nix development shell
declares `aarch64-darwin`, `aarch64-linux`, and `x86_64-linux`; it does not
declare an x86-64 Darwin shell.

## Regression coverage map

| Coverage | Existing regression locations |
| --- | --- |
| LLVM wrapper ownership, verification, pass errors, and representative lowered IR | `tests/test_llvm.vrn`; `tests/suite.vrn` cases for LLVM verification, pass errors, SROA, specialization, constant arguments, and dominating computations |
| Source debug info, symbols, C calls, scalar/aggregate ABI, exports, object/executable/static/shared artifacts, and link behavior | `tests/compiler_cli/test_native.py` |
| Cross-target triples, target features, ELF/Mach-O emission, and target ABI aggregate shape | `tests/compiler_cli/test_native.py::test_reader_features_and_cross_target_objects` |
| LLVM optimization outcomes and interactions with Verona lowering | `tests/compiler_cli/test_native_optimization.py`; `tests/compiler_cli/test_optimization.py` |
| Compile-time target/features and manifest target policy | `tests/compiler_contracts.json` references `test_compile_time_context_foreign_targets`, `test_manifest_target_features_and_link_policy`, `test_native_platform_conditionals`, and `test_reader_features_and_cross_target_objects` |
| Core and shared-language behavior to preserve during backend migration | `tests/test_core.py`, `tests/shared_suite.py` |

## Baseline method

`benchmarks/measure.py` compiles the expanded-core scalar-loop fixture in
`benchmarks/scalar-loop.vrn` with `-O2`, seven times, to an object. It reports
median and minimum wall time for the complete compiler process, object bytes,
then links the object with `benchmarks/driver.c` and measures twenty executable
invocations. Runtime therefore includes process startup. Temporary outputs are
removed after each run. Cross-target runs stop after object emission.

Run on the pinned development toolchain:

```sh
python3 projects/native-backend/benchmarks/measure.py
python3 projects/native-backend/benchmarks/measure.py --target x86_64-apple-darwin
python3 projects/native-backend/benchmarks/measure.py --target aarch64-unknown-linux-gnu
python3 projects/native-backend/benchmarks/measure.py --target x86_64-unknown-linux-gnu
```

The clean build measurement is `make clean` followed by `make -j3 build`; it
uses the existing `build/verona` seed. The SDK library path is needed by this
Darwin/Nix setup so static LLVM linking can find `-lz`:

```sh
make clean
SDKROOT="$(xcrun --sdk macosx --show-sdk-path)" \
LIBRARY_PATH="$(xcrun --sdk macosx --show-sdk-path)/usr/lib${LIBRARY_PATH:+:$LIBRARY_PATH}" \
DEVELOPER_DIR="$(xcode-select -p)" \
/usr/bin/time -p make -j3 build
```

## Recorded results

Measured 2026-12-03 on AArch64 Darwin (Apple M1, Darwin 25.1), with LLVM,
Clang, and LLD 23.1.0 from the pinned Nix shell and the macOS 26.1 SDK. The
compiler was built from Verona root commit `629962a9467b2c234d5c91f44332a9e5f1ce877f`
using `build/verona` as the seed. The root checkout had pre-existing modified
submodule worktrees (`base`, `foundation`, `libc`, `llvm`, `testing`); this is a
working-tree baseline, not a pristine-clone result.

| Target | Compile median (7 runs) | Minimum | Object size |
| --- | ---: | ---: | ---: |
| AArch64 Darwin (host default) | 0.017866 s | 0.017396 s | 384 B |
| x86-64 Darwin | 0.017865 s | 0.017377 s | 336 B |
| AArch64 Linux | 0.017864 s | 0.017406 s | 568 B |
| x86-64 Linux | 0.017876 s | 0.017405 s | 536 B |

On the AArch64 Darwin host, the linked benchmark executable was 16,888 bytes;
twenty process invocations had a 0.002535 s median and 0.002111 s minimum.
`make clean && make -j3 build` completed in 128.70 s (`user` 126.29 s,
`sys` 1.09 s). The clean build includes the compiler, formatter, and project
tool, but not test suites. The build was run with the Xcode SDK `usr/lib` in
`LIBRARY_PATH` to resolve `-lz`.

These measurements establish a reproducible baseline for one scalar workload
and one host. They do not characterize large application builds, Linux native
runtime, debug builds, or runtime behavior on x86-64. Future comparisons should
run the same script and clean-build procedure with matching compiler source,
toolchain, host, and SDK; use a broader workload set before drawing general
performance conclusions.
