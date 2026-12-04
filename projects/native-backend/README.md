# Verona native backend

This project implements Verona's compiler-owned native object backend, replacing
LLVM in the normal code-generation path. The initial targets are x86-64 and
AArch64 on Linux and Darwin. It emits linkable ELF or Mach-O object files and
leaves final executable and shared-library linking to the platform linker.

See [LLVM-BASELINE.md](LLVM-BASELINE.md) for the current LLVM use inventory,
regression coverage map, and initial performance and object-size measurements.
See [TARGET-ABI.md](TARGET-ABI.md) for the initial target triple, data layout,
object format, and C ABI contract.

The work is tracked by Verona issue [#24](https://github.com/verona-project/verona/issues/24)
and is developed on the `issue-24-native-backend` branch. The implementation
is organized around its sub-issues:

- [#28: Inventory LLVM use and establish baselines](https://github.com/verona-project/verona/issues/28)
- [#32: Specify target triples, data layout, and C ABI rules](https://github.com/verona-project/verona/issues/32)
- [#29: Define Verona backend IR and code-generation boundary](https://github.com/verona-project/verona/issues/29)
- [#26: Implement ELF and Mach-O object emission](https://github.com/verona-project/verona/issues/26)
- [#30: Implement x86-64 code generation and ABI lowering](https://github.com/verona-project/verona/issues/30)
- [#27: Implement AArch64 code generation and ABI lowering](https://github.com/verona-project/verona/issues/27)
- [#25: Add ABI, C interoperability, and differential tests](https://github.com/verona-project/verona/issues/25)
- [#33: Measure performance and add baseline optimizations](https://github.com/verona-project/verona/issues/33)
- [#31: Migrate the compiler to the Verona backend and deprecate LLVM](https://github.com/verona-project/verona/issues/31)

Keep the system linker as the final-link step. Direct machine-code emission is
out of scope for this project.
