# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

xv6-labs-2025 — the MIT 6.1810 (6.S081) teaching OS, RISC-V, for the 2025 course. This repo is a work-in-progress **net lab**: the current branch `net` adds an Intel E1000 NIC driver and a minimal Ethernet/IP/UDP stack on top of standard xv6.

**Important variant vs. the official lab:** this repo's net code does NOT use `struct mbuf`. Buffers are raw `kalloc()`'d 4096-byte pages holding a whole Ethernet frame, passed around as `char *buf, int len` (`e1000_transmit(char*, int)`, `net_rx(char*, int)`). Online solutions that use mbufs need adapting.

## Build & test

Requires a riscv64 GNU toolchain and qemu (system-riscv64) in PATH. The Makefile auto-detects the toolchain prefix.

- `make qemu` — build and boot xv6 in QEMU (drop to shell with Ctrl-A x)
- `make kernel/kernel` — compile just the kernel (fast syntax check)
- `make grade` — run the current lab's grader (`conf/lab.mk` selects the lab)
- `./grade-lab-net` — run the net lab grader directly
- `make clean`

Inside xv6, the net test program is `nettest` (user/nettest.c). The grader pairs xv6 with the host-side Python server `nettest.py`.

## Architecture

Standard xv6 layout: `kernel/` (RISC-V kernel), `user/` (user programs), `mkfs/` (fs image builder), `fs.img` is the built disk image. Key subsystems: boot (`start.c`, `entry.S`), traps/syscalls (`trap.c`, `syscall.c`, `sysproc.c`, `sysfile.c`), process/scheduling (`proc.c`, `swtch.S`), memory (`kalloc.c`, `vm.c`), disk (`bio.c`, `virtio_disk.c`, `log.c`), FS (`fs.c`, `file.c`), locks (`spinlock.c`, `sleeplock.c`).

Net lab additions (compiled only when `LAB=net`, per Makefile):

- `kernel/e1000.c` + `kernel/e1000_dev.h` — E1000 NIC driver. 16-entry TX/RX descriptor rings (`tx_ring`, `rx_ring`), MMIO registers via `regs[]` (word-indexed, hence the `/4` in register macros). Device setup is done in `e1000_init()`; `e1000_transmit()` and `e1000_recv()` are the student TODO parts.
- `kernel/net.c` + `kernel/net.h` — Ethernet/ARP/IP/UDP stack. `net_rx()` demultiplexes by EtherType; `ip_rx()`/`arp_rx()` handle payloads; `sys_bind`/`sys_recv`/`sys_send` are the UDP syscalls (bind/recv are student TODOs; send is given).
- `kernel/pci.c` — PCI enumeration, finds the E1000 and calls `e1000_init()`.

Receive path: E1000 DMA → `e1000_intr` → `e1000_recv` → `net_rx` → `arp_rx` / `ip_rx` → per-port socket queue (`struct sock` in net.h) → `sys_recv`. Transmit path: `sys_send` builds eth+ip+udp headers in a kalloc'd page → `e1000_transmit`.

Config constants: xv6 MAC `52:54:00:12:34:56`, xv6 IP `10.0.2.15`, qemu host MAC `52:55:0a:00:02:02` (in net.c, also hardcoded into e1000.c's receive-address filter).

## Net lab invariants (non-obvious)

- **Buffer ownership is single-writer and must be freed exactly once.** Transmit: caller frees on `e1000_transmit` failure; on success the driver stashes the pointer and frees it when reusing the TX slot (DD bit set). Receive: `e1000_recv` hands the buffer to `net_rx()` and must kalloc a **fresh** buffer for the descriptor (net_rx path frees the old one); unbound-port packets are dropped with `kfree`.
- **Locks:** `netlock` guards the global `sockets` list; each `struct sock`'s `lock` guards its `rxq` queue; `e1000_lock` guards the TX ring. Never hold a spinlock across `copyout`/`copyin` (they may sleep); `sleep(chan, lk)` atomically releases `lk` and `wakeup(chan)` must be called while holding it. RX queue consumers must re-check in a `while` loop (wakeup is a broadcast).
- **Byte order:** all header fields on the wire are big-endian; use `ntohs`/`ntohl`/`htons`/`htonl` from net.h (macros over `bswaps`/`bswapl`).
- **Descriptor protocol:** TX slots are free iff `status & E1000_TXD_STAT_DD`; send with `cmd = E1000_TXD_CMD_EOP | E1000_TXD_CMD_RS`, then advance TDT. RX packets appear at `(RDT+1) % RX_RING_SIZE` with DD set; consume and advance RDT. Ring arrays must be 16-byte aligned, ring size a multiple of 128 bytes.
- The spec requires recv to return packets in arrival order (FIFO), not LIFO.

## Conventions

- Kernel code style: 2-space indents (kernel), 4-space (user), no stdlib — use `kalloc`/`kfree`, `memmove`/`memset`, kernel `printf` (formats: `%d %x %s %p %l`). Declarations at top of blocks.
- Some `printf`s are grade-sensitive (e.g. "don't delete this printf; make grade depends on it" in net.c).
- Adding a syscall touches 4 places: `kernel/syscall.h` (SYS_* number), `kernel/syscall.c` (table), `kernel/defs.h` (prototype), `user/usys.pl` (user stub). System-call args are read with `argint`/`argaddr`; user pointers must be dereferenced via `copyin`/`copyout` with `myproc()->pagetable`, never directly.
- `net.h` does not include `types.h` itself (it relies on the includer) — standalone IDE lint errors about `uint8`/`uint16`/`uint32` in net.h are false positives; `make kernel/kernel` is authoritative.
