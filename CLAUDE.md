# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

MIT 6.1810 (xv6-riscv) lab repository: a small re-implementation of Unix v6 for RISC-V, used as a teaching OS. Kernel, filesystem, and user programs all live in this one repo.

**One git branch per lab** — `util`, `syscall`, `traps`, `pgtbl`, `lock`, `fs`, `mmap`, `net`, `cow`. `conf/lab.mk` sets `LAB=<name>` and selects which lab is active; commit lab work on the matching branch. `origin/util` is the base the labs fork from.

The repo lives inside WSL (`Ubuntu-24.04`); build and grading must run inside WSL because the RISC-V toolchain and qemu are installed there. Keep source files LF-only — Windows-side editing flips line endings/modes and shows up as noisy diffs (e.g. `user/usys.pl` mode-only changes).

## Commands

All run inside WSL, from the repo root:

- `make qemu` — build kernel + `fs.img` and boot into the xv6 shell
- `make qemu-gdb` — boot with a gdb stub; attach gdb on port `id -u % 5000 + 25000` (the generated `.gdbinit` handles this)
- `make grade` — `make clean`, then run `./grade-lab-$(LAB)` (adds `-v` verbosity automatically)
- `make GRADEFLAGS=<name> grade` — run only tests whose title contains `<name>` (case-insensitive substring; space-separate multiple names). E.g. `make GRADEFLAGS="simple cowtest" grade`
- `make clean`

Inside the xv6 shell, run user programs by name (e.g. `cowtest`, `usertests -q`, `ls`). For debugging, `make qemu-gdb` + gdb is the standard workflow.

`time.txt` must contain a single integer (hours spent on the lab) — the `time` test (1 point) reads it and fails otherwise.

## Architecture

- **`kernel/`** — the whole OS, linked as one static executable (`kernel/kernel.ld`). All kernel code shares a single namespace; cross-file declarations are centralized in `kernel/defs.h`. Key files:
  - `riscv.h` — RISC-V arch constants and helpers: PTE flags (note the spare `PTE_RSW` bits usable for lab flags, e.g. COW), page-mask macros, `satp`/`sfence_vma`/`w_stvec` CSR accessors.
  - `memlayout.h` — the virtual address map (kernel at high addresses, trampoline, kstack per proc, direct-mapped RAM).
  - `vm.c` — page tables: `walk`, `mappages`, `uvmcopy`, `uvmunmap`, `copyin`/`copyout`. Most memory labs (pgtbl, lazy, cow) are centered here.
  - `kalloc.c` — physical page allocator (`kalloc`/`kfree`); the COW lab adds page refcounts here.
  - `proc.c` / `proc.h` — process table and lifecycle: `allocproc`, `fork`, `exec`, `growproc`, context switching.
  - `trap.c` + `trampoline.S`/`kernelvec.S` — user/kernel trap entry; page-fault handling (scause 13/15) lives here.
  - `syscall.c` — dispatch table mapping syscall numbers (`syscall.h`) to implementations in `sysproc.c`/`sysfile.c`. New syscalls must be added to the table, `syscall.h`, and `user/usys.pl`.
  - `fs.c`/`log.c`, `bio.c`, `sleeplock.c` — journaling filesystem over virtio disk.
- **`user/`** — user programs, compiled to freestanding RISC-V binaries (no libc). Syscall entry stubs are generated from `user/usys.pl` into `usys.S`; user-facing declarations are in `user/user.h`. Built binaries are `_`-prefixed (`_cowtest`).
- **`mkfs/`** — builds the `fs.img` filesystem image from the user programs.

## Labs and grading

- The Makefile wires `LAB` to user test programs via `ifeq ($(LAB),...)` blocks (Makefile ~178–282): e.g. `cow` builds `_cowtest`, `pgtbl` builds `_pgtbltest`, `util` builds `_find`/`_sixfive`/`_memdump`. `fs` forces `CPUS=1`; `net` adds e1000 + pcap options to qemu.
- `make grade` runs `./grade-lab-$(LAB)` — each lab branch carries its own script (e.g. `grade-lab-cow`) that uses `gradelib.py` (repo root). That harness boots qemu, feeds shell commands, and regex-matches output; `check_time()` reads `time.txt`. `test-xv6.py` is a separate direct-boot harness (`./test-xv6.py usertests`, `-q` for quick, `crash`, `log`).
- The grading framework boots qemu with `-nographic` and asserts on stdout, so stray debug prints in kernel code break tests that regex-match output.
