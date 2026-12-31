/* dlint.h - internal definitions */
#ifndef DLINT_H
#define DLINT_H

#include "dl.h"

typedef unsigned char dl_byte;
typedef unsigned long dl_long;

/* Section numbers used in object files */
#define SECT_ABS   0
#define SECT_TEXT  1
#define SECT_DATA  2
#define SECT_BSS   3
#define SECT_STACK 4
#define SECT_LAST  10
#define SECT_COMM  0xfe
#define SECT_XREF  0xff

/* Kinds of value. The difference of two addresses is a constant. */
#define KIND_CONST 0
#define KIND_ADDR  1

/* A symbol defined by a unit */
typedef struct {
	char *name;
	dl_long value;
	dl_long common; /* size if this is a common symbol, otherwise 0 */
	int kind;
} dl_symbol;

/* A numbered reference (external or common) of an object */
typedef struct {
	const char *name;
	dl_long value;
	dl_long common;
	int kind;
} dl_ref;

/* An object file being linked */
typedef struct {
	const dl_byte *image;
	dl_long size; /* up to the end command */
	char name[64];
	dl_long sect_size[SECT_BSS + 1];
	dl_long sect_base[SECT_BSS + 1];
	dl_long align;
	dl_ref *refs;
	int nrefs;
	int ndefs;
	dl_long name_bytes;
} dl_object;

struct dl_unit {
	struct dl_unit *next;
	int closed;
	int users; /* number of units that refer to this one */
	struct dl_unit **deps;
	int ndeps;
	char *memory;
	dl_symbol *syms;
	int nsyms;
	char *names;
};

/* dl.c */
int dl__fail(const char *where, const char *what, const char *name);

/* dlobj.c */
dl_long dl__get32(const dl_byte *p);
int dl__get16(const dl_byte *p);
dl_long dl__command_size(const dl_byte *image, dl_long pos, dl_long size);
int dl__scan(dl_object *o, const dl_byte *image, dl_long size);
int dl__execute(dl_object *o);

/* dlcache.s */
void dl__flush_cache(void);

#endif
