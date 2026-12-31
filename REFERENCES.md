# References

These sources were read to learn file formats, interfaces and behavior. No code
was copied or translated from them, so their licenses do not apply to this
library. Each source remains under its own terms.

- HLK v3.01 source by そると (included in the HLKX repository as HLK301S.LZH), https://github.com/kg68k/hlkx - meaning of the object file commands, operators and range checks, numbering of references, alignment records (`src/dlobj.c`)
- HLKX v1.1.0 by TcbnErik, https://github.com/kg68k/hlkx - linker options (`Makefile`); its output gave the expected values of the expression tests (`test/t_dl.c`)
- HAS v3.09 source by Y.Nakamura (archives/HAS309SR.LZH in the HAS060X repository), https://github.com/kg68k/has060xx - layout of the object files that the assembler writes (`src/dlobj.c`)
- oar v1.0.4 source by 大野博雄, http://retropc.net/x68000/software/develop/ar/oar/ - layout of archive files (`src/dl.c`)
- 060turbo.sys source by M.Kamada (misc/060tsys in XEiJ), https://stdkmd.net/xeij/ - IOCS _SYS_STAT for the cache flush, and the MPU type at $0cbc (`src/dlcache.s`)
- POSIX.1-2024 (The Open Group Base Specifications Issue 8), dlopen(), dlsym(), dlclose() and dlerror(), https://pubs.opengroup.org/onlinepubs/9799919799/functions/dlopen.html - shape of the API (`src/dl.h`)
