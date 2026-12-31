# libdl - run-time linking for Human68k

**English** | [日本語](README.ja.md)

A C library that loads Human68k object files (`*.o`) and archives (`*.a`) at
run time, links them, and lets you call them. Like a linker, it interprets the
command stream in the object file to build code and data in memory.

## Usage

```c
dl_handle h;
int (*add)(int, int);

h = dl_open("plugin.o", 0);
if (h == NULL) {
    printf("%s\n", dl_error());
    return 1;
}
add = (int (*)(int, int))dl_sym(h, "_add");
```

Names are exactly those in the object file. The library never adds or removes
a leading `_`: the C function `add()` is `"_add"`, an assembler label `start`
is `"start"`.

To let modules use functions and variables of the host program, including
library functions such as `printf`, register them before `dl_open`:

```c
static const dl_export exports[] = {
    { "_host_print", (void *)host_print },
    { NULL, NULL }
};

dl_add_exports(exports);
```

See `src/dl.h` for all functions and `sample/` for a working example.

## Linking rules

- References are looked up in the modules opened together, then in the host's
  tables, then in modules opened earlier.
- A closed module stays in memory while another module uses it.
- Common symbols (uninitialized C variables) are merged by name, take the
  largest size and start at 0. They are shared with the host and with modules
  opened earlier; make a variable `static` to keep it private.
- Initialization functions are not called automatically.

## Limits

- Relative sections (`.rdata` etc.), relative commons and `.stack` are errors.
- 16-bit references to the host may be out of range, which is an error.
- `.request` is ignored, and XC libraries (`*.L`) cannot be loaded.
- Do not call the library from interrupt handlers.

## Build

On Human68k with GNU make, `gcc.x`, `has060.x`, `oar.x` and `hlkx.r`:

```
make            build libdl.a
make sample     build the sample
make test       run the tests
```

Set the environment variables `include` and `lib` to the directories of the
headers and libraries.

To use `has060x.x`, set the environment variable `GCC_AS` to `has060x` and run
`make AS=has060x`. Both LIBC and XC work; for XC:

```
make test LIBS="CLIB.L DOSLIB.L IOCSLIB.L FLOATFNC.L -lgnu"
```

Tested with Human68k 3.02 on emulated machines with a 68000 and a 68030 (caches
on), not on real hardware. The library invalidates the instruction cache after
loading, but the emulator does not model cache contents, so the effect of that
is untested.

## References and license

See [REFERENCES.md](REFERENCES.md). Licensed under [MIT-0](LICENSE).
