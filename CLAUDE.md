# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

MIT 6.1810 xv6-labs-2025: xv6, the RISC-V teaching operating system, extended with lab
exercises. Each lab is developed on its own git branch (`util`, `syscall`, `pgtbl`, `traps`, …).

The **active lab** is selected by `conf/lab.mk` (`LAB=traps` right now), not by the branch name
alone. The Makefile and the grader both key off `LAB`, so `conf/lab.mk` and the checked-out branch
must agree before building or grading.

## Build, run, test

Requires a RISC-V GNU toolchain and `qemu-system-riscv64` (>= 7.2) on `PATH`. `TOOLPREFIX` is
auto-detected from `riscv64-unknown-elf-` / `riscv64-elf-` / `riscv64-linux-gnu-`.

- `make qemu` — build the kernel and a fresh `fs.img`, then boot interactive xv6 (the previous
  `fs.img` is backed up to `fs.img.bk`)
- `make qemu-fs` — boot using the existing `fs.img` without rebuilding it
- `make kernel/kernel` — build only the kernel
- `make fs.img` — build only the disk image
- `make clean` — remove all build artifacts
- `make qemu-gdb` — boot under a GDB stub (attach `gdb` from a second terminal)

`CFLAGS` includes `-Werror`, so any compiler warning fails the build.

### Running tests

- `make grade` — full run of the current lab's grader (`./grade-lab-$(LAB)`, e.g. `grade-lab-traps`).
  It runs `make clean` first and boots qemu once per test.
- `./grade-lab-traps` — run the grader directly (`-v` for verbose output).
- `./test-xv6.py <name>` — non-interactive single test, e.g. `./test-xv6.py usertests` or
  `./test-xv6.py -q usertests` (quick subset).
- To run one user program by hand: `make qemu`, then type its name at the xv6 `$` prompt.

The graders are Python scripts built on `gradelib.py` (which defines the `Runner` and `@test`
machinery). Each `grade-lab-*` script declares tests that boot qemu, type commands at the shell,
and assert on captured output.

## Architecture

A monolithic kernel split across two directories: `kernel/` (the kernel) and `user/` (user
programs linked against a tiny libc: `ulib.c`, `umalloc.c`, `printf.c`).

Cross-cutting flows worth understanding (each spans several files):

- **Boot → first process**: `kernel/entry.S` → `start.c` → `main.c` (init CPUs/devices, then `userinit`).
- **Syscall path**: user `ecall` → `trampoline.S` → `trap.c` `usertrap()` → `syscall.c` `syscall()`
  → `syscalls[]` dispatch table → handlers in `sysproc.c` / `sysfile.c`.
- **Traps/interrupts**: `trap.c` (user + kernel trap handlers), `trampoline.S` (the trampoline
  page that crosses user↔kernel), `kernelvec.S` (kernel interrupt vector).
- **Processes**: `proc.c` (proc table, scheduler, `fork`/`exit`/`wait`), `swtch.S` (context switch).
- **Memory**: `vm.c` (page tables), `kalloc.c` (physical allocator), `memlayout.h` (memory map),
  `riscv.h` (CSR/register macros).
- **Filesystem**: `fs.c`, `bio.c` (buffer cache), `log.c` (journaling), `file.c`, `pipe.c`.

Shared cross-file declarations live in `kernel/defs.h`; tunables live in `kernel/param.h`.

### Adding a system call (edit all six places)

1. `kernel/syscall.h` — `#define SYS_foo <next number>`
2. `kernel/syscall.c` — add `extern uint64 sys_foo(void);` plus `[SYS_foo] sys_foo,` in `syscalls[]`
3. implement `sys_foo()` (usually in `kernel/sysproc.c` or `kernel/sysfile.c`)
4. `kernel/defs.h` — `uint64 sys_foo(void);`
5. `user/user.h` — user-visible prototype
6. `user/usys.pl` — `entry("foo");` (regenerates `user/usys.S`; no Makefile change needed)

Syscall args arrive in `a0`–`a5` and the number in `a7`. In the kernel read args via
`argint()` / `argaddr()` / `argstr()`, then `return` the value (it lands in `p->trapframe->a0`).

### Adding a user program

Write `user/foo.c`, then add `$U/_foo\` to `UPROGS` in the `Makefile` — either the always-on list
or the matching `ifeq ($(LAB),...)` block. The `_%` pattern rule links it automatically.

## Gotchas

- `conf/lab.mk` and the current branch must agree, or you build/grade the wrong lab.
- This repo lives on a Windows host accessed via WSL; with `core.autocrlf=true`, files show up as
  "modified" with an empty `git diff --stat` (`0 insertions`). Harmless; `git config core.autocrlf false`
  (inside WSL) silences it.
- `user/usys.pl` and `user/user.h` deviate from upstream xv6 for the `sbrk`/lazy lab (a `sys_sbrk`
  symbol and a `sbrklazy` prototype). These are intentional — do not "correct" them to match upstream.
- `answers-<lab>.txt` is graded manually; the grader's `check_answers()` is only a sanity check.
- `make qemu` always rebuilds `fs.img` and backs up the previous one to `fs.img.bk`.
