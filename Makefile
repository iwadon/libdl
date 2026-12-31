# Makefile for Human68k (GNU make, gcc, has060, oar, hlkx)
#
#   make         build libdl.a
#   make test    build and run the tests
#   make sample  build the sample
#   make clean
#
# Commands avoid shell features, because /bin/sh may not exist. Programs are
# started with '\' in the path, because Human68k does not accept '/' there.
#
# Programs are linked with LIBC. For XC:
#   make test LIBS="CLIB.L DOSLIB.L IOCSLIB.L FLOATFNC.L -lgnu"

CC = gcc
AS = has060
AR = oar
LD = hlkx
RM = rm -f

CFLAGS = -O -Wall -Isrc
# -l makes hlkx search the directory in the environment variable "lib"
LDFLAGS = -l
LIBS = -lc -lgnu

LIB = libdl.a
LIBOBJS = src/dl.o src/dlobj.o src/dlcache.o

CMODS = test/madd.o test/mhost.o test/mcoma.o test/mcomb.o test/mdef.o
SMODS = test/mbss.o test/mconst.o test/mexpr.o test/mpc.o test/mhelp.o \
	test/malign.o test/mrange.o test/mrdata.o
MODS = $(CMODS) $(SMODS) test/madd2.o test/tmods.a

.PHONY: all test sample clean

all: $(LIB)

$(LIB): $(LIBOBJS)
	$(RM) $(LIB)
	$(AR) -c $(LIB) $(LIBOBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(AS) -o $@ $<

src/dl.o src/dlobj.o: src/dl.h src/dlint.h

test/t_dl.o test/t_bad.o sample/host.o: src/dl.h

test/madd2.o: test/madd.c
	$(CC) $(CFLAGS) -c $< -o $@

test/tmods.a: test/madd.o test/mpc.o test/mhelp.o
	$(RM) $@
	$(AR) -c $@ test/madd.o test/mpc.o test/mhelp.o

test/t_dl.x: test/t_dl.o $(LIB)
	$(LD) $(LDFLAGS) -o $@ test/t_dl.o $(LIB) $(LIBS)

test/t_bad.x: test/t_bad.o $(LIB)
	$(LD) $(LDFLAGS) -o $@ test/t_bad.o $(LIB) $(LIBS)

test: test/t_dl.x test/t_bad.x $(MODS)
	test\\t_dl.x test
	test\\t_bad.x test

sample: sample/host.x sample/plugin.o

sample/host.x: sample/host.o $(LIB)
	$(LD) $(LDFLAGS) -o $@ sample/host.o $(LIB) $(LIBS)

clean:
	$(RM) $(LIB) $(LIBOBJS)
	$(RM) $(CMODS) test/madd2.o test/tmods.a
	$(RM) $(SMODS)
	$(RM) test/t_dl.o test/t_dl.x test/t_bad.o test/t_bad.x
	$(RM) sample/host.o sample/host.x sample/plugin.o
