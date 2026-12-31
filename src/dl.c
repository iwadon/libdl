/*
 * dl.c - loading, linking and unloading of modules
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dlint.h"

#define MESSAGE_SIZE 256
#define ROUND_UP(n, a) (((n) + (a) - 1) & ~((a) - 1))

typedef struct dl_table {
	struct dl_table *next;
	const dl_export *exports;
} dl_table;

/* An input file held in memory while linking */
typedef struct dl_input {
	struct dl_input *next;
	dl_byte *image;
} dl_input;

/* Everything that lives only during one dl_open call */
typedef struct {
	dl_input *inputs;
	dl_object *objs;
	int nobjs;
	int room;
} dl_link;

static dl_table *tables = NULL;
static struct dl_unit *units = NULL; /* oldest first */
static char message[MESSAGE_SIZE] = "no error";

static void append(const char *s)
{
	int used;

	used = strlen(message);
	strncpy(message + used, s, MESSAGE_SIZE - 1 - used);
	message[MESSAGE_SIZE - 1] = '\0';
}

/* Set the message to "where: what: name" and return -1 */
int dl__fail(const char *where, const char *what, const char *name)
{
	message[0] = '\0';
	if (where != NULL) {
		append(where);
		append(": ");
	}
	append(what);
	if (name != NULL) {
		append(": ");
		append(name);
	}
	return -1;
}

const char *dl_error(void)
{
	return message;
}

int dl_add_exports(const dl_export *table)
{
	dl_table *t;
	dl_table **end;

	if (table == NULL) {
		return dl__fail(NULL, "no export table", NULL);
	}
	t = (dl_table *)malloc(sizeof(dl_table));
	if (t == NULL) {
		return dl__fail(NULL, "out of memory", NULL);
	}
	t->next = NULL;
	t->exports = table;
	for (end = &tables; *end != NULL; end = &(*end)->next)
		;
	*end = t;
	return 0;
}

static dl_symbol *find_symbol(struct dl_unit *u, const char *name)
{
	int i;

	for (i = 0; i < u->nsyms; i++) {
		if (strcmp(u->syms[i].name, name) == 0) {
			return &u->syms[i];
		}
	}
	return NULL;
}

/* Record that u uses the memory of dep */
static int add_dependency(struct dl_unit *u, struct dl_unit *dep)
{
	struct dl_unit **p;
	int i;

	for (i = 0; i < u->ndeps; i++) {
		if (u->deps[i] == dep) {
			return 0;
		}
	}
	p = (struct dl_unit **)malloc((u->ndeps + 1) * sizeof(*p));
	if (p == NULL) {
		return dl__fail(NULL, "out of memory", NULL);
	}
	for (i = 0; i < u->ndeps; i++) {
		p[i] = u->deps[i];
	}
	p[u->ndeps++] = dep;
	if (u->deps != NULL) {
		free(u->deps);
	}
	u->deps = p;
	dep->users++;
	return 0;
}

/*
 * Look a name up outside the unit: first the host, then open units.
 * Returns 1 if found, 0 if not, -1 on error.
 */
static int find_outside(struct dl_unit *u, dl_ref *ref, const char *where)
{
	dl_table *t;
	const dl_export *e;
	struct dl_unit *other;
	dl_symbol *s;

	for (t = tables; t != NULL; t = t->next) {
		for (e = t->exports; e->name != NULL; e++) {
			if (strcmp(e->name, ref->name) == 0) {
				ref->value = (dl_long)e->addr;
				ref->kind = KIND_ADDR;
				return 1;
			}
		}
	}
	for (other = units; other != NULL; other = other->next) {
		if (other->closed) {
			continue;
		}
		s = find_symbol(other, ref->name);
		if (s == NULL) {
			continue;
		}
		if (s->common != 0 && ref->common > s->common) {
			return dl__fail(where, "common symbol is larger than the loaded one", ref->name);
		}
		if (add_dependency(u, other) < 0) {
			return -1;
		}
		ref->value = s->value;
		ref->kind = s->kind;
		return 1;
	}
	return 0;
}

/* --- input --- */

static dl_object *new_object(dl_link *l)
{
	dl_object *p;
	int room;

	if (l->nobjs == l->room) {
		room = l->room == 0 ? 4 : l->room * 2;
		p = (dl_object *)malloc(room * sizeof(dl_object));
		if (p == NULL) {
			dl__fail(NULL, "out of memory", NULL);
			return NULL;
		}
		if (l->nobjs > 0) {
			memcpy(p, l->objs, l->nobjs * sizeof(dl_object));
			free(l->objs);
		}
		l->objs = p;
		l->room = room;
	}
	p = &l->objs[l->nobjs++];
	memset(p, 0, sizeof(*p));
	return p;
}

/* Copy as much of s as fits into a 64 byte name, starting at used */
static void set_name(char *name, int used, const char *s)
{
	strncpy(name + used, s, 63 - used);
	name[63] = '\0';
}

static int add_image(dl_link *l, const char *path, const dl_byte *image, dl_long size)
{
	dl_object *o;
	dl_long pos, len;
	char member[25];
	int used;

	if (size < 6 || dl__get32(image) != 0xd1000000UL || dl__get16(image + 4) != 2) {
		o = new_object(l);
		if (o == NULL) {
			return -1;
		}
		set_name(o->name, 0, path);
		return dl__scan(o, image, size);
	}

	/* archive: each member is a 32 byte header and an object file */
	for (pos = 6; pos < size; pos += len) {
		if (size - pos < 32) {
			return dl__fail(path, "broken archive", NULL);
		}
		len = dl__get32(image + pos + 24);
		memcpy(member, image + pos, 24);
		member[24] = '\0';
		pos += 32;
		if (len == 0 || (len & 1) || len > size - pos) {
			return dl__fail(path, "broken archive", NULL);
		}
		o = new_object(l);
		if (o == NULL) {
			return -1;
		}
		set_name(o->name, 0, path);
		used = strlen(o->name);
		if (used < 62) {
			o->name[used] = ':';
			set_name(o->name, used + 1, member);
		}
		if (dl__scan(o, image + pos, len) < 0) {
			return -1;
		}
	}
	return 0;
}

static int add_file(dl_link *l, const char *path)
{
	FILE *fp;
	long size;
	dl_input *in;

	fp = fopen(path, "rb");
	if (fp == NULL) {
		return dl__fail(path, "cannot open", NULL);
	}
	if (fseek(fp, 0L, 2) != 0 || (size = ftell(fp)) < 0 || fseek(fp, 0L, 0) != 0) {
		fclose(fp);
		return dl__fail(path, "cannot read", NULL);
	}
	in = (dl_input *)malloc(sizeof(dl_input));
	if (in != NULL) {
		in->image = (dl_byte *)malloc((size_t)size + 1);
		if (in->image == NULL) {
			free(in);
			in = NULL;
		}
	}
	if (in == NULL) {
		fclose(fp);
		return dl__fail(path, "out of memory", NULL);
	}
	in->next = l->inputs;
	l->inputs = in;
	if (fread(in->image, 1, (size_t)size, fp) != (size_t)size) {
		fclose(fp);
		return dl__fail(path, "cannot read", NULL);
	}
	fclose(fp);
	return add_image(l, path, in->image, (dl_long)size);
}

/* --- linking --- */

static dl_symbol *add_symbol(struct dl_unit *u, char **names, const char *name)
{
	dl_symbol *s;

	s = &u->syms[u->nsyms++];
	s->name = *names;
	strcpy(*names, name);
	*names += strlen(name) + 1;
	s->value = 0;
	s->common = 0;
	s->kind = KIND_ADDR;
	return s;
}

/* Values of ordinary symbols are offsets until the memory is allocated */
static int define_symbols(struct dl_unit *u, dl_object *o, char **names, int flags)
{
	dl_long pos;
	const char *name;
	dl_symbol *s;
	int lo;

	for (pos = 0; pos < o->size; pos += dl__command_size(o->image, pos, o->size)) {
		lo = o->image[pos + 1];
		name = (const char *)o->image + pos + 6;
		if (o->image[pos] != 0xb2 || lo > SECT_BSS) {
			continue;
		}
		if (find_symbol(u, name) != NULL) {
			if (flags & DL_FIRST_WINS) {
				continue;
			}
			return dl__fail(o->name, "duplicate symbol", name);
		}
		s = add_symbol(u, names, name);
		s->value = dl__get32(o->image + pos + 2);
		if (lo == SECT_ABS) {
			s->kind = KIND_CONST;
		} else {
			s->value += o->sect_base[lo];
		}
	}
	return 0;
}

/* Merge common symbols by name. Those defined elsewhere take no space. */
static int define_commons(struct dl_unit *u, dl_link *l, char **names)
{
	dl_object *o;
	dl_ref *ref;
	dl_symbol *s;
	int i, j, found;

	for (i = 0; i < l->nobjs; i++) {
		o = &l->objs[i];
		for (j = 0; j < o->nrefs; j++) {
			ref = &o->refs[j];
			if (ref->common == 0) {
				continue;
			}
			s = find_symbol(u, ref->name);
			if (s == NULL) {
				found = find_outside(u, ref, o->name);
				if (found < 0) {
					return -1;
				}
				if (found) {
					continue;
				}
				s = add_symbol(u, names, ref->name);
				s->common = ref->common;
			} else if (s->common != 0 && ref->common > s->common) {
				s->common = ref->common;
			}
		}
	}
	return 0;
}

static int resolve(struct dl_unit *u, dl_object *o)
{
	dl_ref *ref;
	dl_symbol *s;
	int i, found;

	for (i = 0; i < o->nrefs; i++) {
		ref = &o->refs[i];
		s = find_symbol(u, ref->name);
		if (s != NULL) {
			ref->value = s->value;
			ref->kind = s->kind;
			continue;
		}
		found = find_outside(u, ref, o->name);
		if (found < 0) {
			return -1;
		}
		if (!found) {
			return dl__fail(o->name, "undefined symbol", ref->name);
		}
	}
	return 0;
}

static int link_objects(struct dl_unit *u, dl_link *l, int flags)
{
	dl_object *o;
	dl_long size, align, base, name_bytes;
	char *names;
	int i, sect, ndefs;

	/* place text, data and bss of all objects, relative to 0 */
	size = 0;
	align = 4;
	name_bytes = 0;
	ndefs = 0;
	for (i = 0; i < l->nobjs; i++) {
		o = &l->objs[i];
		if (o->align > align) {
			align = o->align;
		}
		ndefs += o->ndefs;
		name_bytes += o->name_bytes;
	}
	for (sect = SECT_TEXT; sect <= SECT_BSS; sect++) {
		for (i = 0; i < l->nobjs; i++) {
			o = &l->objs[i];
			size = ROUND_UP(size, o->align);
			o->sect_base[sect] = size;
			size += o->sect_size[sect];
		}
	}

	/* the size of common symbols is known only after merging them, so
	   symbols are defined first and moved when the memory is allocated */
	u->syms = (dl_symbol *)malloc((ndefs + 1) * sizeof(dl_symbol));
	u->names = (char *)malloc((size_t)name_bytes + 1);
	if (u->syms == NULL || u->names == NULL) {
		return dl__fail(NULL, "out of memory", NULL);
	}
	names = u->names;
	for (i = 0; i < l->nobjs; i++) {
		if (define_symbols(u, &l->objs[i], &names, flags) < 0) {
			return -1;
		}
	}
	if (define_commons(u, l, &names) < 0) {
		return -1;
	}
	for (i = 0; i < u->nsyms; i++) {
		if (u->syms[i].common != 0) {
			size = ROUND_UP(size, 4UL);
			u->syms[i].value = size;
			size += u->syms[i].common;
		}
	}

	u->memory = (char *)malloc((size_t)(size + align));
	if (u->memory == NULL) {
		return dl__fail(NULL, "out of memory", NULL);
	}
	memset(u->memory, 0, (size_t)(size + align));
	base = ROUND_UP((dl_long)u->memory, align);
	for (i = 0; i < l->nobjs; i++) {
		for (sect = SECT_TEXT; sect <= SECT_BSS; sect++) {
			l->objs[i].sect_base[sect] += base;
		}
	}
	for (i = 0; i < u->nsyms; i++) {
		if (u->syms[i].kind == KIND_ADDR) {
			u->syms[i].value += base;
		}
	}

	for (i = 0; i < l->nobjs; i++) {
		if (resolve(u, &l->objs[i]) < 0 || dl__execute(&l->objs[i]) < 0) {
			return -1;
		}
	}
	dl__flush_cache();
	return 0;
}

static void free_unit(struct dl_unit *u)
{
	int i;

	for (i = 0; i < u->ndeps; i++) {
		u->deps[i]->users--;
	}
	if (u->deps != NULL) {
		free(u->deps);
	}
	if (u->memory != NULL) {
		free(u->memory);
	}
	if (u->syms != NULL) {
		free(u->syms);
	}
	if (u->names != NULL) {
		free(u->names);
	}
	free(u);
}

/* Link what has been read, unless status is an error, and clean up */
static dl_handle finish(dl_link *l, int status, int flags)
{
	struct dl_unit *u;
	struct dl_unit **end;
	dl_input *in;
	int i;

	u = NULL;
	if (status == 0 && l->nobjs == 0) {
		status = dl__fail(NULL, "nothing to load", NULL);
	}
	if (status == 0) {
		u = (struct dl_unit *)calloc(1, sizeof(struct dl_unit));
		if (u == NULL) {
			dl__fail(NULL, "out of memory", NULL);
		} else if (link_objects(u, l, flags) < 0) {
			free_unit(u);
			u = NULL;
		} else {
			for (end = &units; *end != NULL; end = &(*end)->next)
				;
			*end = u;
		}
	}
	for (i = 0; i < l->nobjs; i++) {
		if (l->objs[i].refs != NULL) {
			free(l->objs[i].refs);
		}
	}
	if (l->objs != NULL) {
		free(l->objs);
	}
	while ((in = l->inputs) != NULL) {
		l->inputs = in->next;
		free(in->image);
		free(in);
	}
	return u;
}

/* --- public functions --- */

dl_handle dl_open_files(const char *const *paths, int flags)
{
	dl_link l;
	int status;

	memset(&l, 0, sizeof(l));
	status = 0;
	while (status == 0 && *paths != NULL) {
		status = add_file(&l, *paths++);
	}
	return finish(&l, status, flags);
}

dl_handle dl_open(const char *path, int flags)
{
	const char *paths[2];

	paths[0] = path;
	paths[1] = NULL;
	return dl_open_files(paths, flags);
}

dl_handle dl_open_mem(const void *image, unsigned long size, int flags)
{
	dl_link l;

	memset(&l, 0, sizeof(l));
	return finish(&l, add_image(&l, "(memory)", (const dl_byte *)image, size), flags);
}

/* Check a handle without touching memory that may have been freed */
static int is_open(dl_handle handle)
{
	struct dl_unit *u;

	for (u = units; u != NULL; u = u->next) {
		if (u == handle) {
			return !u->closed;
		}
	}
	return 0;
}

void *dl_sym(dl_handle handle, const char *name)
{
	dl_symbol *s;

	if (!is_open(handle)) {
		dl__fail(NULL, "invalid handle", NULL);
		return NULL;
	}
	s = find_symbol(handle, name);
	if (s == NULL) {
		dl__fail(NULL, "symbol not found", name);
		return NULL;
	}
	return (void *)s->value;
}

int dl_close(dl_handle handle)
{
	struct dl_unit **p;
	struct dl_unit *u;

	if (!is_open(handle)) {
		return dl__fail(NULL, "invalid handle", NULL);
	}
	handle->closed = 1;
	/* freeing a unit may release the ones it used, so start over */
	p = &units;
	while ((u = *p) != NULL) {
		if (u->closed && u->users == 0) {
			*p = u->next;
			free_unit(u);
			p = &units;
		} else {
			p = &u->next;
		}
	}
	return 0;
}
