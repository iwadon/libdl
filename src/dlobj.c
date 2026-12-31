/*
 * dlobj.c - interpreter for the command stream of Human68k object files
 *
 * An object file is a list of commands for the linker. dl__scan() checks
 * every command once, so dl__execute() can read operands without checks.
 */
#include <stdlib.h>
#include <string.h>
#include "dlint.h"

#define STACK_SIZE 64
#define SIZE_LIMIT 0x1000000UL

typedef struct {
	dl_long value;
	int kind;
} dl_value;

int dl__get16(const dl_byte *p)
{
	return (p[0] << 8) | p[1];
}

dl_long dl__get32(const dl_byte *p)
{
	return ((dl_long)dl__get16(p) << 16) | (dl_long)dl__get16(p + 2);
}

/* Size of a string with its padding to an even offset, or 0 if unterminated */
static dl_long string_size(const dl_byte *image, dl_long pos, dl_long size)
{
	dl_long p;

	for (p = pos; p < size; p++) {
		if (image[p] == 0) {
			return ((p + 2) & ~1UL) - pos;
		}
	}
	return 0;
}

/* Size of the command at pos, or 0 if it is unknown or truncated */
dl_long dl__command_size(const dl_byte *image, dl_long pos, dl_long size)
{
	int hi, lo, is_sect, is_ref, text;
	dl_long n, s;

	if (pos + 2 > size) {
		return 0;
	}
	hi = image[pos];
	lo = image[pos + 1];
	is_sect = lo <= SECT_LAST;
	is_ref = lo >= 0xfc;
	text = 0;
	n = 0;

	switch (hi) {
	case 0x00:
		n = lo == 0 ? 2 : 0;
		break;
	case 0x10:
		n = 2 + (((dl_long)lo + 2) & ~1UL);
		break;
	case 0x20:
		n = is_sect && lo != 0 ? 6 : 0;
		break;
	case 0x30:
		n = lo == 0 ? 6 : 0;
		break;
	case 0x40: case 0x41: case 0x42: case 0x43: case 0x46:
		n = is_sect ? 6 : is_ref ? 4 : 0;
		break;
	case 0x45: case 0x47:
		n = lo >= 0xfe ? 4 : 0;
		break;
	case 0x51: case 0x52: case 0x53: case 0x56:
		n = is_sect ? 10 : is_ref ? 8 : 0;
		break;
	case 0x55: case 0x57:
		n = lo >= 0xfe ? 8 : 0;
		break;
	case 0x65: case 0x69: case 0x6b:
		n = is_sect && lo != 0 ? 8 : 0;
		break;
	case 0x80:
		n = is_sect ? 6 : is_ref ? 4 : 0;
		break;
	case 0x90: case 0x91: case 0x92: case 0x93: case 0x96: case 0x99:
		n = lo == 0 ? 2 : 0;
		break;
	case 0xa0:
		n = lo >= 0x01 && lo <= 0x1d && lo != 0x08 ? 2 : 0;
		break;
	case 0xb0:
		n = lo == 0xff ? 6 : 0;
		text = 1;
		break;
	case 0xb2:
		n = is_sect || is_ref ? 6 : 0;
		text = 1;
		break;
	case 0xc0:
		n = is_sect && lo != 0 ? 6 : 0;
		text = 1;
		break;
	case 0xd0:
		n = lo == 0 ? 6 : 0;
		text = 1;
		break;
	case 0xe0:
		n = lo == 0 ? 8 : lo == 1 ? 2 : 0;
		text = lo == 1;
		break;
	}
	if (n == 0 || n > size - pos) {
		return 0;
	}
	if (text) {
		s = string_size(image, pos + n, size);
		if (s == 0) {
			return 0;
		}
		n += s;
		if (n > size - pos) {
			return 0;
		}
	}
	return n;
}

/*
 * Check the whole command stream and collect section sizes and references.
 * o->name must be set. o->refs is allocated here and freed by the caller.
 */
int dl__scan(dl_object *o, const dl_byte *image, dl_long size)
{
	dl_long pos, n, value;
	int hi, lo, count, pass;
	const char *name;

	o->image = image;
	o->align = 2;
	if (size < 8 || dl__get16(image) != 0xd000) {
		return dl__fail(o->name, "not an object file", NULL);
	}
	count = 0;
	for (pass = 0; pass < 2; pass++) {
		for (pos = 0;; pos += n) {
			n = dl__command_size(image, pos, size);
			if (n == 0) {
				return dl__fail(o->name, "broken or unknown command", NULL);
			}
			hi = image[pos];
			lo = image[pos + 1];
			if (hi == 0) {
				break;
			}
			if (hi == 0xb0 || (hi == 0xb2 && lo >= 0xfc)) {
				/* references are numbered in order of appearance */
				if (pass == 1) {
					o->refs[count].name = (const char *)image + pos + 6;
					o->refs[count].common = lo == SECT_COMM ?
						dl__get32(image + pos + 2) : 0;
				}
				count++;
			}
			if (pass == 1) {
				continue;
			}
			if (hi == 0xb2) {
				name = (const char *)image + pos + 6;
				value = dl__get32(image + pos + 2);
				if (lo == 0xfc || lo == 0xfd) {
					return dl__fail(o->name, "relative common is not supported", name);
				}
				if (lo == SECT_COMM) {
					if (value == 0 || value >= SIZE_LIMIT) {
						return dl__fail(o->name, "bad size of common symbol", name);
					}
				} else if (lo <= SECT_LAST) {
					if (name[0] == '*') {
						/* not a symbol: alignment as a power of 2 */
						if (value > 8) {
							return dl__fail(o->name, "bad alignment", NULL);
						}
						if (value > 1) {
							o->align = 1UL << value;
						}
						continue;
					}
					if (lo > SECT_BSS) {
						return dl__fail(o->name, "symbol in unsupported section", name);
					}
				}
				if (lo != SECT_XREF) {
					o->ndefs++;
					o->name_bytes += strlen(name) + 1;
				}
			} else if (hi == 0xc0) {
				value = dl__get32(image + pos + 2);
				if (value >= SIZE_LIMIT) {
					return dl__fail(o->name, "bad section size", NULL);
				}
				if (lo <= SECT_BSS) {
					o->sect_size[lo] = value;
				} else if (value != 0) {
					return dl__fail(o->name, "unsupported section",
						(const char *)image + pos + 6);
				}
			}
		}
		if (pass == 0) {
			o->size = pos;
			o->nrefs = count;
			if (count == 0) {
				break;
			}
			o->refs = (dl_ref *)calloc(count, sizeof(dl_ref));
			if (o->refs == NULL) {
				return dl__fail(o->name, "out of memory", NULL);
			}
			count = 0;
		}
	}
	return 0;
}

/* Apply an operator to the stack. Returns an error message or NULL. */
static const char *calculate(dl_value *stack, int *depth, int op)
{
	dl_value *a, *b;
	dl_long x, y;
	long sx, sy;
	int n;

	if (*depth < (op >= 0x09 ? 2 : 1)) {
		return "expression stack underflow";
	}
	b = &stack[*depth - 1];
	if (op == 0x02) { /* unary plus */
		return NULL;
	}
	if (op < 0x09) {
		if (b->kind != KIND_CONST) {
			return "address in unsupported expression";
		}
		y = b->value;
		switch (op) {
		case 0x01: y = 0UL - y; break;
		case 0x03: y = y == 0 ? ~0UL : 0; break;
		case 0x04: y = (y >> 8) & 0xff; break;
		case 0x05: y &= 0xff; break;
		case 0x06: y >>= 16; break;
		case 0x07: y &= 0xffff; break;
		}
		b->value = y;
		return NULL;
	}

	a = b - 1;
	x = a->value;
	y = b->value;
	(*depth)--;
	if (op == 0x0f) {
		if (b->kind == KIND_ADDR && a->kind == KIND_CONST) {
			return "address in unsupported expression";
		}
		a->value = x - y;
		a->kind = a->kind == b->kind ? KIND_CONST : KIND_ADDR;
		return NULL;
	}
	if (op == 0x10) {
		if (a->kind == KIND_ADDR && b->kind == KIND_ADDR) {
			return "address in unsupported expression";
		}
		a->value = x + y;
		if (b->kind == KIND_ADDR) {
			a->kind = KIND_ADDR;
		}
		return NULL;
	}
	if (a->kind != KIND_CONST || b->kind != KIND_CONST) {
		return "address in unsupported expression";
	}
	sx = (long)x;
	sy = (long)y;
	n = (int)(y & 63);
	switch (op) {
	case 0x09: x *= y; break;
	case 0x0a:
	case 0x0b:
		if (y == 0) {
			return "division by zero";
		}
		{
			/* divide magnitudes: '/' on negatives is not portable in C89 */
			dl_long ux = sx < 0 ? 0UL - x : x;
			dl_long uy = sy < 0 ? 0UL - y : y;
			if (op == 0x0a) {
				x = ux / uy;
				if ((sx < 0) != (sy < 0)) {
					x = 0UL - x;
				}
			} else {
				x = ux % uy; /* never negative, as in hlk */
			}
		}
		break;
	case 0x0c: x = n < 32 ? x >> n : 0; break;
	case 0x0d: x = n < 32 ? x << n : 0; break;
	case 0x0e:
		if (n > 31) {
			n = 31;
		}
		x = sx < 0 ? ~(~x >> n) : x >> n;
		break;
	case 0x11: x = x == y ? ~0UL : 0; break;
	case 0x12: x = x != y ? ~0UL : 0; break;
	case 0x13: x = x < y ? ~0UL : 0; break;
	case 0x14: x = x <= y ? ~0UL : 0; break;
	case 0x15: x = x > y ? ~0UL : 0; break;
	case 0x16: x = x >= y ? ~0UL : 0; break;
	case 0x17: x = sx < sy ? ~0UL : 0; break;
	case 0x18: x = sx <= sy ? ~0UL : 0; break;
	case 0x19: x = sx > sy ? ~0UL : 0; break;
	case 0x1a: x = sx >= sy ? ~0UL : 0; break;
	case 0x1b: x &= y; break;
	case 0x1c: x ^= y; break;
	case 0x1d: x |= y; break;
	}
	a->value = x;
	return NULL;
}

/* Write the contents of the sections. Bases and references must be set. */
int dl__execute(dl_object *o)
{
	dl_value stack[STACK_SIZE];
	dl_long offset[SECT_BSS + 1];
	const dl_byte *p;
	const char *err;
	const char *name;
	dl_byte *out;
	dl_long pos, n, len, i;
	dl_value v;
	long s, low, high;
	int hi, lo, sect, depth, width, pad, number;

	for (sect = 0; sect <= SECT_BSS; sect++) {
		offset[sect] = 0;
	}
	sect = SECT_TEXT;
	depth = 0;
	for (pos = 0; pos < o->size; pos += n) {
		n = dl__command_size(o->image, pos, o->size);
		p = o->image + pos;
		hi = p[0];
		lo = p[1];
		if (hi >= 0xb0) {
			continue;
		}
		name = NULL;
		if (hi == 0x20) {
			if (lo > SECT_BSS) {
				return dl__fail(o->name, "unsupported section", NULL);
			}
			sect = lo;
			continue;
		}
		if (hi == 0xa0) {
			err = calculate(stack, &depth, lo);
			if (err != NULL) {
				return dl__fail(o->name, err, NULL);
			}
			continue;
		}

		/* fetch the operand */
		v.value = 0;
		v.kind = KIND_CONST;
		if (hi >= 0x40 && hi <= 0x80) {
			if (lo >= 0xfc || (hi & 0xf0) == 0x60) {
				number = dl__get16(p + ((hi & 0xf0) == 0x60 ? 6 : 2));
				if (number < 1 || number > o->nrefs) {
					return dl__fail(o->name, "bad reference number", NULL);
				}
				v.value = o->refs[number - 1].value;
				v.kind = o->refs[number - 1].kind;
				name = o->refs[number - 1].name;
				if ((hi & 0xf0) == 0x50) {
					v.value += dl__get32(p + 4);
				}
			} else {
				if (lo > SECT_BSS) {
					return dl__fail(o->name, "unsupported section", NULL);
				}
				v.value = dl__get32(p + 2);
				if ((hi & 0xf0) == 0x50) {
					v.value += dl__get32(p + 6);
				}
				if (lo != SECT_ABS) {
					v.value += o->sect_base[lo];
					v.kind = KIND_ADDR;
				}
			}
		}
		if (hi == 0x80) {
			if (depth == STACK_SIZE) {
				return dl__fail(o->name, "expression is too complex", NULL);
			}
			stack[depth++] = v;
			continue;
		}
		if ((hi & 0xf0) == 0x60) {
			if (lo > SECT_BSS) {
				return dl__fail(o->name, "unsupported section", NULL);
			}
			if (v.kind != KIND_ADDR) {
				return dl__fail(o->name, "PC relative reference to a constant", name);
			}
			v.value -= o->sect_base[lo] + dl__get32(p + 2);
			v.kind = KIND_CONST;
		}
		if ((hi & 0xf0) == 0x90) {
			if (depth == 0) {
				return dl__fail(o->name, "expression stack underflow", NULL);
			}
			v = stack[--depth];
		}

		/* decide how much is written, and the range of the value */
		pad = 0;
		width = 0;
		low = high = 0;
		if (hi == 0x10) {
			len = (dl_long)lo + 1;
		} else if (hi == 0x30) {
			len = dl__get32(p + 2);
		} else {
			switch (hi) {
			case 0x40: case 0x90:
				pad = 1;
				width = 1; low = -0x80L; high = 0xffL;
				break;
			case 0x43: case 0x47: case 0x53: case 0x57: case 0x93:
				width = 1; low = -0x80L; high = 0xffL;
				break;
			case 0x6b:
				width = 1; low = -0x80L; high = 0x7fL;
				break;
			case 0x41: case 0x45: case 0x51: case 0x55: case 0x91:
				width = 2; low = -0x8000L; high = 0xffffL;
				break;
			case 0x65: case 0x69: case 0x99:
				width = 2; low = -0x8000L; high = 0x7fffL;
				break;
			default:
				width = 4;
				break;
			}
			len = pad + width;
		}
		if (len > o->sect_size[sect] - offset[sect]) {
			return dl__fail(o->name, "section overflow", NULL);
		}
		out = (dl_byte *)(o->sect_base[sect] + offset[sect]);
		offset[sect] += len;
		if (hi == 0x30) {
			continue; /* the memory is already clear */
		}
		if (sect == SECT_BSS) {
			return dl__fail(o->name, "data in bss section", NULL);
		}
		if (hi == 0x10) {
			memcpy(out, p + 2, (size_t)len);
			continue;
		}
		if (width < 4) {
			if (v.kind != KIND_CONST) {
				return dl__fail(o->name, "address does not fit in 16 bits", name);
			}
			s = (long)v.value;
			if (s < low || s > high) {
				return dl__fail(o->name, "value out of range", name);
			}
		}
		if (pad) {
			*out++ = 0;
		}
		for (i = width; i > 0; i--) {
			out[i - 1] = (dl_byte)(v.value & 0xff);
			v.value >>= 8;
		}
	}
	return 0;
}
