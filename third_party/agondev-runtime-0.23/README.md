# agondev v0.23 · shared ADL runtime subset

Source and change manifest, 2026-12-21. For single-threaded C on Agon MOS.
The package targets **agondev v0.23**, not arbitrary SDK versions. It covers
AGONZONE 0.2.0 and the common runtime needs of AGONOIDS (which must replace
its own `strtoul` call before switching). It is not a full C library.

## Provenance and terms

Base: [AgonPlatform/agondev v0.23](https://github.com/AgonPlatform/agondev/tree/43b66c104c5b99a3048a4905f6dd8c8e1f8d2af3),
commit `43b66c104c5b99a3048a4905f6dd8c8e1f8d2af3`. Original paths below
are relative to that commit. [sources.mk](sources.mk) lists the 136 selected
translation units in SDK archive order (Linux AArch64, original archive
SHA-256 `17baefd5acab60969b2b0407dae228c9ed24d42c4db9927609b02d1f05029e87`).
Only the selected sources are supplied. No SDK archive is required at link time.

| Files here | Origin and changes by Tobias Erichsen, 2026-12-21 | Terms |
|---|---|---|
| `src/lib/{libc,libclang,libcrt0,libmos,libvdp}/` | Same paths, unmodified, including `libc/console_input.h`. `lladd.src` supports the optional profiler. | LGPL v3 |
| `src/lib/libgpio/` | Same paths; changed only the include and added a change notice. | LGPL v3 |
| `include/` except files listed below | `release/include/` with the same relative paths. Includes Dean Belfield's `agon/mos.inc` and Paul Cawte's `stdio.inc`. | LGPL v3 |
| `include/errno.h` | `release/include/errno.h` reduced to `errno` and `EINVAL`; omitted unrelated manual excerpts. | LGPL v3 |
| `linker.conf` | `release/config/linker.conf`, unmodified. Heap bounds are address constants only. | LGPL v3 |
| `startup/crt0.src`, `startup/arg_processing.c` | `src/lib/libcrt0/`; removed heap setup and dynamic exit list, use bounded callbacks, check registration and clean up partial redirections. | LGPL v3; startup attribution below |
| `startup/static_exit.c`, `include/joystick-ports.inc`, `runtime.mk`, `sources.mk` | New static exit handling, four I/O addresses from [eZ80F92 PS0153](https://github.com/AgonPlatform/agondev/blob/89c07dd1e5ced72be0dee01e6bab451a9a5ed1a6/docs/ez80f92_datasheet.pdf) tables 7–8, and local build rules. | MIT |
| `src/setflag.asm` | Independent signed comparison helper from [AGONOIDS v0.2.1](https://github.com/to-pse/agonoids/blob/f522c6742967d1fc2c72f6b68aa1135d8471c6b7/src/setflag.asm), unmodified. | MIT |
| `src/textformat.c`, `include/textformat.h` | AGONZONE 0.1.74 `061044f`, based on AGONOIDS v0.2.1 `f522c674`; adapted the integer formatter to stdio names and return counts. Released here under MIT by the original author. | MIT |

The [maintainer's statement](https://github.com/AgonPlatform/agondev/issues/59#issuecomment-7671949799)
and the [AgDev](https://github.com/pcawte/AgDev) and
[CEdev](https://github.com/CE-Programming/toolchain) origins inform the
[LGPL v3](LICENSES/LGPL-3.0.txt) attribution. The v0.23 tag lacks a root
license. Preserve the individual notices. Paul Cawte adapted CE startup and
Dean Belfield's `init.asm` from the [Agon BBC BASIC ADL port](https://github.com/breakintoprogram/agon-bbc-basic-adl/tree/3901c2de520c3e9f96ad6f5f0ad9aaec3663e65f);
retain the [zlib notice](LICENSES/Zlib-agon-bbc-basic-adl.txt),
Copyright (c) 1984–2000 R.T. Russell, and mark alterations.

Local contributions Copyright (c) 2026 Tobias Erichsen. The [MIT terms](LICENSES/MIT.txt)
also apply separately to the new `close_redirect` helper, not to the
surrounding file. The MIT grant covers the independent additions listed
above. It does not relicense the inherited runtime or the modified LGPL
files. Keep both the [GPL](LICENSES/GPL-3.0.txt) and LGPL texts with them.
The `LICENSES/` directory contains the texts referenced by the source files.
Provided without warranty.

## Build and relink

Use the v0.23 tools on `PATH`. The application sets `LDHAS_ARG_PROCESSING=1`
and `LDHAS_EXIT_HANDLER=1` before the SDK include. Include this fragment
immediately afterwards, before expanding `CFLAGS`:

```make
include $(shell agondev-config --makefile)
include third_party/agondev-runtime-0.23/runtime.mk
```

Keep application sources in `src/`, with no local duplicates of `setflag` or
`textformat`. Use `#include "textformat.h"` for the incremental helpers.
Recompile all consumers: the `TextFormat` layout now includes output state.
`make runtime` builds the four direct objects and the archive (the formatter
followed by the selected SDK members) under `$(OBJDIR)/agondev-runtime-0.23`.
The normal application target builds them automatically, using this package's
headers and linker script. No SDK library search path is added.

To relink, edit the desired runtime sources. For AGONZONE, run `make
BUILD=release clean` then `make BUILD=release` from the application root.
Check the `LOAD` lines and member attribution in `bin/agonzone.map`.
Use `BUILD=development` and `bin-development/` for the other variant. See the application's
build instructions for a worked example. When distributing a statically
linked application include matching library and application sources, build
and installation information and notices per LGPL §4 and GPL §§5–6.

## Supported interface

* `atexit` and `on_exit` share 33 slots. Command-line redirection consumes
  one slot. Both return 0 on success and −1 for a null function or full
  table. Normal exit runs callbacks newest first; `_Exit` and `abort` bypass
  them. No heap. MOS reports a handle count on close, not media errors.
* `printf` and `snprintf` use the declarations in `<stdio.h>`. This temporary
  replacement supports literal text, `%%`, `%c`, `%s` (decimal minimum width,
  optional `-` for left alignment), `%d`, `%ld`, `%u`, `%lu` (unsigned
  decimal fields allow space-padded minimum widths) and **only** `%02X`
  for an unsigned byte value. Hex always prints the low byte in two digits.
  Supply the correct promoted types. `read_ulong` must stay out of line:
  v0.23 `-O2` can otherwise read byte 3 from the next argument.
* On success the result is the character count excluding the final NUL,
  including characters truncated by `snprintf`. A nonzero size leaves a
  terminated buffer; `snprintf(NULL, 0, ...)` counts only. Console output
  goes through `putchar`, including redirection. A reported output error,
  unrecognized conversion or count beyond `INT_MAX` returns −1.
* Use only the listed templates. Unsupported flag/width combinations may be
  ignored or misformatted. No floats, precision, `*`, general hex, `ll`,
  positional arguments or other printf-family implementations. Declarations
  in SDK headers do not imply that the full SDK is linked. Host fixtures use
  `rt_printf`/`rt_snprintf` so their own libc remains independent.
