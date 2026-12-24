# coreboot for the Gigabyte B550 AORUS ELITE V2 (Ryzen 5000)

A fork of [coreboot](https://www.coreboot.org) that adds:

- `soc/amd/vermeer`: AMD Ryzen 5000 desktop processors (Vermeer), without AGESA on the x86 side
- `drivers/amd/promontory19`: the B550 chipset, whose firmware the host has to load
- `superio/ite/it8688e`: fan curves and the CPU temperature
- `mainboard/gigabyte/b550_aorus_elite_v2`: this board
- `util/amdfwread`, `util/amdfwtool`: take the PSP firmware out of the board vendor's BIOS file and pack it, at build time

It also fixes and extends some shared code: Resizable BAR, `soc/amd/common`, ACPI and `superio/ite/common`. The
[patch list](https://github.com/24bit192kHz/b550-coreboot/blob/main/docs/patches.md) has one line for each change. coreboot's own README is [here](../README.md).

## Which page do you need?

The guides are in a second repository, [b550-coreboot](https://github.com/24bit192kHz/b550-coreboot), with the build script, the flash tools,
an emulator of the board and the tests.

| You have | Read |
|---|---|
| this exact board, rev 1.0 (rev 1.1 is untested) | [this-board.md](https://github.com/24bit192kHz/b550-coreboot/blob/main/docs/this-board.md): build, install, first start, recovery |
| another AM4 board with a Ryzen 5000 | [similar-board.md](https://github.com/24bit192kHz/b550-coreboot/blob/main/docs/similar-board.md): what you can reuse, what to change, where to get each value |
| questions about the chips | the pages in `Documentation/` listed below |

## Branches

| Branch | Content |
|---|---|
| `main` | coreboot's main branch, unmodified |
| `upstream` | the port as a series of patches: coreboot at `ccfc2cf86eda`, 6 open changes from coreboot's review (98211 to 98216), then 46 patches of at most 300 lines |
| `board` | `upstream` and 5 more patches: start next to the vendor BIOS, log in the flash, hang guard |

`board` is what runs on the author's PC. `upstream` is what should go into coreboot, and what to start from for another board.

```sh
git log --oneline ccfc2cf86eda..upstream        # the series
git show <commit>                               # one patch, with the reason and the test in its message
```

## Status

Tested with a Ryzen 9 5950X and four DDR4-3200 modules: all cores with boost, PCIe Gen4, Resizable BAR, NVMe, SATA, USB, network, sound,
fan control, restart, power off and start from power off. Payloads: GRUB and edk2.

**Not tested: a complete image.** In all tests, coreboot's stages were in a free part of the flash and AMD's firmware started them with the
vendor BIOS's own directories. The build can make a complete 16 MiB image, but nobody has started one. Have an external programmer
before you try.

Not supported: S3, Ryzen 3000 (Matisse), processors with graphics (Renoir, Cezanne). Other Ryzen 5000 desktop processors than the 5950X are untested.

## Source layout

| Path | Content | Documentation |
|---|---|---|
| `src/soc/amd/vermeer/dxio.c`, `pcie.c` | training of the PCIe links | [vermeer.md](../Documentation/soc/amd/vermeer.md) |
| `src/soc/amd/vermeer/mp.c`, `cpu.c`, `core_msr.h` | start of the threads, core settings | same page |
| `src/soc/amd/vermeer/power.c`, `cppc.c` | power management and boost | same page |
| `src/soc/amd/vermeer/nbio.c`, `fch.c`, `pci_windows.c` | I/O die | same page |
| `src/soc/amd/vermeer/apob.c`, `dmi.c`, `memmap.c` | what the PSP reports about the RAM | same page |
| `src/soc/amd/vermeer/fw.cfg`, `Makefile.mk` | PSP firmware from the vendor BIOS | [b550_aorus_elite_v2.md](../Documentation/mainboard/gigabyte/b550_aorus_elite_v2.md) |
| `src/drivers/amd/promontory19/` | B550 chipset | [promontory19.md](../Documentation/drivers/promontory19.md) |
| `src/superio/ite/it8688e/`, `ite/common/env_ctrl.c` | fans, temperatures | [it8688e.md](../Documentation/superio/ite/it8688e.md) |
| `src/mainboard/gigabyte/b550_aorus_elite_v2/` | the board | [b550_aorus_elite_v2.md](../Documentation/mainboard/gigabyte/b550_aorus_elite_v2.md) |
| `src/mainboard/.../dual/` | only in `board`: start next to the vendor BIOS | [how-it-works.md](https://github.com/24bit192kHz/b550-coreboot/blob/main/docs/how-it-works.md) |

## Build

The easy way is `build.sh` in [b550-coreboot](https://github.com/24bit192kHz/b550-coreboot), which also makes the payloads. By hand:

```sh
git clone -b upstream https://github.com/24bit192kHz/coreboot && cd coreboot
make crossgcc-i386 CPUS=$(nproc)
make menuconfig
#   Mainboard:  GIGABYTE, B550 AORUS ELITE V2
#   Chipset:    "Vendor BIOS image to take the PSP firmware from" = path of Gigabyte's file B550AORUSELITEV2.F20c
#   Payload:    an ELF file or edk2
make            # build/coreboot.rom, 16 MiB, for offset 0x1000000 of the 32 MiB flash
```

## Credits

- Aleksandre Todadze wrote the six open changes for Vermeer (98211 to 98216) and found how the SMU releases the threads,
  see [coreboot-msi-ms7b86](https://gitlab.com/Scada04/coreboot-msi-ms7b86). Fabian Druschke uploaded them and ported two more boards,
  see [Knogle/coreboot](https://github.com/Knogle/coreboot). The first version of this port started from that tree.
- Michał Kopeć and Michał Żygowski (3mdeb): `amdfwtool` for Vermeer and Promontory. Arthur Heymans: `CUSTOM_AP_START`.
- [illumos](https://github.com/oxidecomputer/illumos-gate) by Oxide and AMD's openSIL: names and meaning of most registers.

Each commit names its author.

## Licence

As coreboot: GPL-2.0, see the header of each file. The vendor's firmware is not in this repository.
