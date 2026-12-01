# LLVM IR: Linkage, Visibility and Runtime Preemption

> Linux ELF context. These properties determine how symbols are resolved and what the optimizer can assume.

## 1. Linkage（链接类型）

Linkage controls how a global value participates in linking across LLVM modules. Global storage and symbol visibility are separate concepts.

| Linkage | Scope of named references | Object-file symbol |
|---|---|---|
| `external` (default) | Across modules | Global symbol |
| `internal` | Current module only | Local symbol, if retained |
| `private` | Current module only | No ordinary named symbol required |

```llvm
@a = global i32 10
@b = internal global i32 20
@c = private global i32 30
```

- C file-scope `static` usually maps to `internal`.
- `private` is common for compiler-generated constants, such as string literals.
- Both `private` and `internal` globals have static storage duration; neither is a stack variable. Their addresses can still escape the module.

## 2. Visibility（可见性）

Visibility controls symbol exposure across ELF shared objects (`.so` files).

| Visibility | Exported by a shared library normally? | Internal references preemptable? |
|---|---|---|
| `default` | Yes | Usually yes |
| `hidden` | No | No |
| `protected` | Yes | No |

`hidden` differs from `internal`: a hidden symbol with external linkage can be referenced by multiple object files that are linked into the same shared library. An internal symbol is module-local.

## 3. Runtime preemption（运行时抢占性）

- `dso_preemptable` (default unless implied otherwise): a symbol reference may resolve outside the current linkage unit.
- `dso_local`: LLVM may assume the symbol resolves within the current linkage unit (an executable or shared library).

```llvm
define dso_local i32 @f(i32 %x) {
  ret i32 %x
}
```

`dso_local` does not itself prevent symbol export. A default-visibility symbol may be `dso_local` and still be exported.

## 4. Symbol interposition（符号抢占）

Suppose `libA.so` and `libB.so` both define `f()`, and `libB.so` defines `g()` which calls `f()`.

```text
Without local binding (if A wins symbol lookup):
main → libB::g → f@PLT → libA::f

With local binding in B:
main → libB::g → libB::f
```

- **PLT** (Procedure Linkage Table): provides an indirect function-call entry point.
- **GOT** (Global Offset Table): can hold the address resolved by the dynamic loader.
- The loader's symbol lookup order determines which eligible definition wins.

## 5. Why this matters for optimization

```c
int f(int x) { return x * 2; }
int g(void) { return f(10) + 1; }
```

If the compiler can safely assume the local implementation's semantics, it may inline `f`, propagate constants and fold `g` into `return 21;`. Full semantic interposition can prevent such assumptions because another library may supply a different implementation.

`-fno-semantic-interposition` enables more aggressive optimization and, for eligible Clang/ELF definitions, local binding. `-O3` alone is not equivalent to this flag. In LLVM passes, consider both linkage and interposition semantics rather than assuming a visible function body is the one executed at runtime.

## 6. Hands-on experiment

Save the C example above as `test.c` and compare the IR:

```bash
clang -O2 -fPIC -fsemantic-interposition \
  -S -emit-llvm test.c -o preemptable.ll
clang -O2 -fPIC -fno-semantic-interposition \
  -S -emit-llvm test.c -o local.ll
diff -u preemptable.ll local.ll
```

Inspect `dso_local`, the body of `g`, and whether the call to `f` remains. Exact output depends on the compiler version and target.

```bash
clang -fPIC -shared test.c -o libtest.so
nm libtest.so                  # ordinary symbols
nm -D libtest.so               # dynamic symbols
readelf --dyn-syms libtest.so   # dynamic symbol attributes
readelf -r libtest.so           # relocations
objdump -d libtest.so          # disassembly; inspect PLT calls
```

## Key takeaway

**Linkage** controls cross-module name resolution. **Visibility** controls exposure across shared libraries. **Preemption** controls whether references may bind to another linkage unit's definition.

### References

- [LLVM LangRef: Linkage Types](https://llvm.org/docs/LangRef.html#linkage-types)
- [LLVM LangRef: Visibility Styles](https://llvm.org/docs/LangRef.html#visibility-styles)
- [LLVM LangRef: Runtime Preemption Specifiers](https://llvm.org/docs/LangRef.html#runtime-preemption-specifiers)
- [ELF interposition and -Bsymbolic](https://maskray.me/blog/2021-05-16-elf-interposition-and-bsymbolic)
- [-fno-semantic-interposition](https://maskray.me/blog/2021-05-09-fno-semantic-interposition)
