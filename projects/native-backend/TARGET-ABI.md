# Native backend target and C ABI contract

This document specifies the initial object-backend target contract for issue [#32](https://github.com/verona-project/verona/issues/32), part of [#24](https://github.com/verona-project/verona/issues/24). It is the target for the native backend and its C interoperability tests. The contract is for C ABI interfaces represented by Verona's current C-compatible types and generated C headers; it does not define a C++ ABI.

Status: draft for review.

## Supported target triples

| Architecture and OS | Triple used by regression tests | Object |
| --- | --- | --- |
| x86-64 Linux | `x86_64-unknown-linux-gnu` | ELF64, `ET_REL`, `EM_X86_64` |
| x86-64 Darwin | `x86_64-apple-darwin` | 64-bit Mach-O, `MH_OBJECT`, `CPU_TYPE_X86_64` |
| AArch64 Linux | `aarch64-unknown-linux-gnu` | ELF64, `ET_REL`, `EM_AARCH64` |
| AArch64 Darwin | `arm64-apple-darwin` | 64-bit Mach-O, `MH_OBJECT`, `CPU_TYPE_ARM64` |

Linux uses the GNU LP64 userspace ABI. Darwin uses Apple's LP64 ABI. The x86-64 C calling convention on both operating systems is the System V AMD64 ABI. AArch64 Linux uses AAPCS64. AArch64 Darwin follows AAPCS64 with Apple's documented platform differences. The target OS remains significant even where the fixed argument convention is shared.

The compiler supports 64-bit, little-endian data pointers only. Triple aliases must select the same architecture, OS, data layout, and ABI as their canonical form. `arm64` and `aarch64` are architecture spellings, not separate ABIs. The compiler's platform-feature logic recognizes both spellings for Darwin AArch64; the regression fixture uses `arm64-apple-darwin`.

## C data model and memory layout

All four targets use LP64. The C scalar layout contract is:

| C type | Size | Alignment | Notes |
| --- | ---: | ---: | --- |
| `_Bool` / `bool` | 1 | 1 | Verona `bool` has this external representation. |
| `char`, `signed char`, `unsigned char` | 1 | 1 | Plain `char` signedness is target/compiler-defined; use explicit signedness at the C boundary. |
| `short`, `unsigned short` | 2 | 2 | |
| `int`, `unsigned int` | 4 | 4 | |
| `long`, `unsigned long` | 8 | 8 | LP64 on all four targets. |
| `long long`, `unsigned long long` | 8 | 8 | |
| pointer, function pointer, `size_t`, `uintptr_t` | 8 | 8 | Verona pointers are 64-bit. |
| `float` | 4 | 4 | IEEE-754 binary32. |
| `double` | 8 | 8 | IEEE-754 binary64. |

Verona fixed-width integer types map to C `<stdint.h>` types of the same width and signedness. Verona `f32` and `f64` map to `float` and `double`. `long double`, vector types, bit-fields, packed/over-aligned C records, and language-specific C++ objects are outside the supported interop type set. In particular, `long double` differs across the four targets and must not be silently represented by `f64`.

C records use the selected target's natural layout: each field starts at the next offset satisfying its alignment; record alignment is the maximum field alignment; and total record size is rounded up to a multiple of that alignment. An array's element stride is the element's allocated size. Explicit C unions and bit-fields are not Verona types. Verona sum types use Verona's generated tag-and-payload representation; the generated header is authoritative for their C representation. Arrays exported as Verona types use the wrapper declaration in that generated header, not a C parameter-array convention.

The backend must derive field offsets, allocation sizes, and alignments from its target description. It must not infer them from the host executing the compiler. These natural layouts also determine the byte offsets used when an aggregate is classified into ABI register-sized pieces.

## Calling conventions

### x86-64 Linux and Darwin

Both targets use the System V AMD64 C convention. Integer and pointer arguments use the independent register sequence `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`; floating-point arguments use `xmm0` through `xmm7`. Exhausted arguments use the outgoing stack area. The caller aligns `%rsp` to 16 bytes immediately before a call; at callee entry `%rsp + 8` is 16-byte aligned because the return address has been pushed. A 128-byte red zone below `%rsp` is available to leaf code on both systems. The caller reserves the complete outgoing stack-argument area; the first stack argument is adjacent to the return address, and each argument respects its ABI alignment.

Aggregates up to two eightbytes are classified by field content: integer or pointer content gives an `INTEGER` class, floating-only chunks give `SSE`, and the classes are assigned from their corresponding register banks. Aggregates larger than two eightbytes, or otherwise classified `MEMORY`, are passed in memory. If all pieces of an aggregate cannot be assigned to registers, its partial assignments are rolled back and the whole argument is passed in memory. A memory-class result uses a caller-provided result buffer; its address is the hidden first argument in `rdi` and is returned in `rax`.

Integer and pointer results use `rax`, then `rdx` for a two-register result. Floating results use `xmm0`, then `xmm1`. Aggregate results use the same classes and result registers as their corresponding argument classification.

The callee preserves `rbx`, `rbp`, `r12`–`r15`, and `%rsp`. Other general registers and the XMM register bank are caller-saved.

Calls to C variadic functions are unsupported. The backend does not implement C default argument promotions or the variadic register rules. Darwin's x86-64 C calling convention follows the System V AMD64 convention for supported fixed-arity calls; object format and symbol spelling still follow Mach-O rules.

### AArch64 Linux

AArch64 Linux uses the base AAPCS64 LP64 procedure-call standard. Integer and pointer values use `x0`–`x7`; floating-point values use `v0`–`v7`. These are independent argument-register sequences. The stack pointer is 16-byte aligned at public interfaces and whenever used to access memory. There is no user-space red zone in this contract. The caller assigns stack arguments in order, rounding each argument address up to at least 8-byte alignment (or its larger natural alignment), and reserves the complete area before the call.

Homogeneous floating-point aggregates (HFAs) and homogeneous vector aggregates (HVAs) of up to four members use one SIMD/FP register per member when enough registers remain; otherwise the HFA/HVA is passed on the stack, not in general registers. Other composites of at most 16 bytes are copied into consecutive general-purpose registers when the full value fits; otherwise the value is passed on the stack. Composites larger than 16 bytes are passed indirectly via a caller-created, aligned copy. Results that fit the normal register rules are returned as though they were arguments. A result that does not fit is written to caller-provided storage addressed by the hidden `x8` result pointer; `x8` does not consume an `x0`–`x7` argument slot.

Scalar integer/pointer results use `x0` (then `x1` for a two-register result); scalar floating results use `v0`. HFA/HVA results use `v0` onward. Other register-classified composites use `x0` onward.

The callee preserves `x19`–`x29`, `sp`, and the low 64 bits of `v8`–`v15`. `x16` and `x17` are linker scratch registers. `x18` is platform-reserved and must not be used as a general temporary by portable generated code.

Calls to C variadic functions are unsupported. The backend does not implement C default argument promotions or AAPCS64 variadic argument allocation.

### AArch64 Darwin

Fixed-arity scalar, HFA/HVA, small-composite, and indirect-result handling follows AAPCS64 with Apple's platform rules. Apple reserves `x18`; `x29` must maintain a valid frame record except where the platform permits omitting it for leaf functions or tail calls. Apple's user-space red zone is 128 bytes below `sp`; `sp` remains 16-byte aligned at call boundaries.

Apple's ABI differs from generic AAPCS64 for some argument details: it permits 16-byte-aligned integer aggregates to start in an odd-numbered `xN` register, requires the caller to sign- or zero-extend arguments narrower than 32 bits, and allows stack arguments to occupy their actual byte widths; padding is added after the stack arguments as needed to maintain the ABI's stack alignment. For Verona's current types, natural alignment is at most 8 bytes; the 16-byte-register-alignment case is recorded for complete target behavior and future type extensions.

Calls to C variadic functions are unsupported, including on Darwin AArch64. The backend does not implement Apple's variadic stack-argument rules or `va_list`. This contract covers fixed-arity C functions only.

## Concrete interoperability examples

The current C interoperability fixtures already exercise these ABI classes.
The C definitions are in [`tests/external.c`](../../tests/external.c), and the
matching Verona type/function declarations and call tests are in
[`tests/compiler_cli/test_native.py`](../../tests/compiler_cli/test_native.py),
particularly `test_external_functions_and_native_aggregate_layouts`.

The fixture covers a scalar floating-point call, a small integer aggregate, a
homogeneous floating-point aggregate, a mixed floating-point/integer aggregate,
and a large indirect aggregate:

```c
#include <stdbool.h>
#include <stdint.h>

typedef struct { int32_t value; bool flag; } Record;
typedef struct { float x, y; } Floats;
typedef struct { double a, b, c, d; } Quad;
typedef struct { double x; int64_t y; } Mixed;
typedef struct { int64_t elements[3]; } Large;

double fixture_float(double a, float b);
Record fixture_record(Record value);
Floats fixture_floats(Floats value);
Quad fixture_quad(Quad value);
Mixed fixture_mixed(Mixed value);
Large fixture_large(Large value);
```

The corresponding expanded-core Verona declarations use the same field types
and order:

```lisp
(%type Record (product (value i32) (flag bool)))
(%type Floats (product (x f32) (y f32)))
(%type Quad (product (a f64) (b f64) (c f64) (d f64)))
(%type Mixed (product (x f64) (y i64)))
(%type Large (product (elements (array i64 3))))
(%external-function float "fixture_float" (f64 f32) f64)
(%external-function record "fixture_record" (Record) Record)
(%external-function floats "fixture_floats" (Floats) Floats)
(%external-function quad "fixture_quad" (Quad) Quad)
(%external-function mixed "fixture_mixed" (Mixed) Mixed)
(%external-function large "fixture_large" (Large) Large)
```

The existing test calls these C functions from Verona; callback cases in the
same fixture exercise calls back into Verona. Native-export tests in
`test_native.py` cover the reverse direction from a C client using the generated
header.

Expected fixed-argument placement for representative cases:

| Example | x86-64 Darwin/Linux | AArch64 Linux/Darwin |
| --- | --- | --- |
| `fixture_float(a, b)` | `a` in `xmm0`, `b` in `xmm1`; result in `xmm0` | `a` in `d0`, `b` in `s1`; result in `d0` |
| `fixture_record` | One `INTEGER` eightbyte in `rdi`; return in `rax` | One general register (`x0`) in and out |
| `fixture_floats` | One `SSE` eightbyte in `xmm0`; return in `xmm0` | HFA members in `s0`/`s1`; return in the same registers |
| `fixture_quad` | 32-byte `MEMORY` argument on the stack; hidden result pointer in `rdi`, returned in `rax` | HFA members in `v0`–`v3`; return in the same registers |
| `fixture_mixed` | `SSE` chunk in `xmm0`, `INTEGER` chunk in `rdi`; return in `xmm0`/`rax` | Non-HFA 16-byte composite in `x0`/`x1`; return in `x0`/`x1` |
| `fixture_large` | 24-byte `MEMORY` argument on the stack; hidden result pointer in `rdi`, returned in `rax` | Caller-created copy passed indirectly; result buffer address in `x8` |

## Object files and required relocation families

The backend emits a relocatable object, not an executable. Linux objects are ELF64 little-endian; Darwin objects are 64-bit Mach-O. External C names use the target's object-format symbol spelling (Mach-O's leading underscore is not part of the C source name). Emit position-independent code by default so objects remain usable in both executables and the currently supported shared library flow. The platform linker remains responsible for final executable and shared-library links.

The initial relocation set must cover local and external calls, PC-relative local data, external data addresses, GOT/PLT or stub-based references needed for PIC, and linker range-extension veneers/stubs:

| Object target | Required relocation families (examples) |
| --- | --- |
| ELF x86-64 | `R_X86_64_PC32`, `R_X86_64_PLT32`, `R_X86_64_GOTPCREL` / `R_X86_64_GOTPCRELX`, `R_X86_64_64` |
| ELF AArch64 | `R_AARCH64_CALL26`, `R_AARCH64_JUMP26`, `R_AARCH64_ADR_PREL_PG_HI21` with `R_AARCH64_ADD_ABS_LO12_NC`, `R_AARCH64_ADR_GOT_PAGE` with `R_AARCH64_LD64_GOT_LO12_NC`, `R_AARCH64_ABS64` |
| Mach-O x86-64 | `X86_64_RELOC_BRANCH`, `X86_64_RELOC_SIGNED`, `X86_64_RELOC_GOT` / `X86_64_RELOC_GOT_LOAD`, `X86_64_RELOC_UNSIGNED`, paired `X86_64_RELOC_SUBTRACTOR` |
| Mach-O AArch64 | `ARM64_RELOC_BRANCH26`, `ARM64_RELOC_PAGE21` with `ARM64_RELOC_PAGEOFF12`, `ARM64_RELOC_GOT_LOAD_PAGE21` with `ARM64_RELOC_GOT_LOAD_PAGEOFF12`, `ARM64_RELOC_UNSIGNED`, and `ARM64_RELOC_ADDEND` when an explicit addend is needed; ADDEND must precede its associated PAGE21 or PAGEOFF12 relocation |

These are the relocation families required by Verona's initial code and PIC model, not an exhaustive implementation of every ABI relocation. Relocation addends, pairing/order requirements, branch ranges, symbol preemption, and linker-generated PLT entries or veneers must follow the target object ABI.

## Scope limits

- Only the four target combinations above are in scope. A new OS, architecture, data model, endianness, or calling-convention variant needs a separate ABI decision and tests.
- Supported C interop means Verona C-compatible scalars, pointers, products, arrays and sum types as represented by generated headers. It does not promise every C type or arbitrary compiler-specific attributes.
- C variadic calls and variadic Verona functions are unsupported and outside this contract. Compiler-internal features must not rely on backend support for variadic calls.
- Foreign object emission is not native execution evidence. Native integration tests run where a matching host and SDK/sysroot are available; other targets must at least be inspected and linked with an appropriate platform toolchain.


## References

- [System V AMD64 ABI (x86-64 psABI)](https://gitlab.com/x86-psABIs/x86-64-ABI), also used by [Apple's x86-64 C calling convention](https://developer.apple.com/library/archive/documentation/DeveloperTools/Conceptual/LowLevelABI/140-x86-64_Function_Calling_Conventions/x86_64.html).
- [AAPCS64: Procedure Call Standard for the Arm 64-bit Architecture](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst).
- [Apple: Writing ARM64 code for Apple platforms](https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms), including Apple's calling and stack differences.
- [AAELF64: ELF for the Arm 64-bit Architecture](https://github.com/ARM-software/abi-aa/blob/main/aaelf64/aaelf64.rst).
- Apple's [x86-64 Mach-O relocation definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/x86_64/reloc.h), [AArch64 Mach-O relocation definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/arm64/reloc.h), and [Mach-O object format definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h).
- Current Verona behavior and regression points: `src/core.configuration.vrn`, `src/core.target.vrn`, `src/core.cabi.vrn`, `tests/compiler_cli/test_native.py`, and `tests/compiler_contracts.json`.
