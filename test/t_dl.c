/* t_dl.c - tests; the argument is the directory of the modules */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dl.h"

extern int chdir(); /* its header differs between LIBC and XC */

typedef int (*func0)(void);
typedef int (*func2)(int, int);
typedef int *(*funcp)(void);

static int failed = 0;
static int total = 0;

static int host_value = 21;
static int host_twice(int n) { return n * 2; }

static const dl_export exports[] = {
	{ "_host_value", (void *)&host_value },
	{ "_host_twice", (void *)host_twice },
	{ NULL, NULL }
};

static void check(const char *name, int ok)
{
	total++;
	if (!ok) {
		failed++;
	}
	printf("%s %s\n", ok ? "ok  " : "FAIL", name);
	if (!ok) {
		printf("     last error: %s\n", dl_error());
	}
}

static dl_handle open2(const char *a, const char *b, int flags)
{
	const char *files[3];

	files[0] = a;
	files[1] = b;
	files[2] = NULL;
	return dl_open_files(files, flags);
}

/* The open must fail with exactly this message */
static void check_error(const char *name, dl_handle h, const char *expected)
{
	int ok;

	ok = h == NULL && strcmp(dl_error(), expected) == 0;
	check(name, ok);
	if (h != NULL) {
		dl_close(h);
	}
}

static int call0(dl_handle h, const char *name)
{
	func0 f;

	f = (func0)dl_sym(h, name);
	return f == NULL ? -12345 : f();
}

static void test_c_module(void)
{
	dl_handle h;
	func2 add;
	int *count;

	h = dl_open("madd.o", 0);
	check("open C module", h != NULL);
	if (h == NULL) {
		return;
	}
	add = (func2)dl_sym(h, "_add");
	count = (int *)dl_sym(h, "_count");
	check("find symbols", add != NULL && count != NULL);
	if (add != NULL && count != NULL) {
		check("common starts at 0", *count == 0);
		check("call", add(3, 4) == 7 && *count == 1);
	}
	check("exact names only", dl_sym(h, "add") == NULL);
	check("close", dl_close(h) == 0);
	check("close twice fails", dl_close(h) == -1);
	check("sym after close fails", dl_sym(h, "_add") == NULL);
}

static void test_host(void)
{
	dl_handle h;

	check_error("undefined symbol", dl_open("mhost.o", 0),
		"mhost.o: undefined symbol: _host_value");
	check("add exports", dl_add_exports(exports) == 0);
	h = dl_open("mhost.o", 0);
	check("host symbols", h != NULL && call0(h, "_use_host") == 42);
	dl_close(h);
}

static void test_common(void)
{
	dl_handle h, g;
	int *a, *b, *after;

	h = open2("mcoma.o", "mcomb.o", 0);
	check("open two commons", h != NULL);
	if (h != NULL) {
		a = ((funcp)dl_sym(h, "_addr_a"))();
		b = ((funcp)dl_sym(h, "_addr_b"))();
		after = (int *)dl_sym(h, "_after");
		check("commons are merged", a == b && a == (int *)dl_sym(h, "_shared"));
		check("largest size is used", after >= a + 8 || after < a);
		dl_close(h);
	}
	h = open2("mcoma.o", "mdef.o", 0);
	check("definition beats common", h != NULL &&
		*((funcp)dl_sym(h, "_addr_a"))() == 77);
	dl_close(h);

	h = dl_open("mcomb.o", 0);
	g = dl_open("mcoma.o", 0);
	check("common shared between handles", h != NULL && g != NULL &&
		((funcp)dl_sym(h, "_addr_b"))() == ((funcp)dl_sym(g, "_addr_a"))());
	dl_close(g);
	dl_close(h);

	h = dl_open("mcoma.o", 0);
	check_error("loaded common is too small", dl_open("mcomb.o", 0),
		"mcomb.o: common symbol is larger than the loaded one: _shared");
	dl_close(h);
}

static void test_sections(void)
{
	dl_handle h;
	long *buffer;
	int i, clear;

	h = dl_open("mbss.o", 0);
	check("open bss module", h != NULL);
	if (h != NULL) {
		check("data around bss", *(long *)dl_sym(h, "_first") == 0x11111111L &&
			*(long *)dl_sym(h, "_second") == 0x22222222L);
		check("text around bss", call0(h, "_code") == 0x33333333);
		buffer = (long *)dl_sym(h, "_buffer");
		clear = 1;
		for (i = 0; i < 16; i++) {
			if (buffer[i] != 0) {
				clear = 0;
			}
		}
		check("bss is clear", clear);
		dl_close(h);
	}
	h = dl_open("malign.o", 0);
	check("alignment", h != NULL && ((long)dl_sym(h, "aligned") & 15) == 0);
	dl_close(h);
	h = open2("mpc.o", "mhelp.o", 0);
	check("PC relative", h != NULL && call0(h, "start") == 42);
	dl_close(h);
}

static void test_expressions(void)
{
	/* the values that hlkx gives for the same objects */
	static const long expected[] = {
		8, 2, -35, -2, 1, -5, 0, 1, 7, 6, 40, 37, -1,
		0, -1, 0, -1, -1, 1, 44, 307
	};
	dl_handle h;
	long *e;
	short *w;
	signed char *b;
	int i, n;
	char name[32];

	h = open2("mexpr.o", "mconst.o", 0);
	check("open expressions", h != NULL);
	if (h == NULL) {
		return;
	}
	e = (long *)dl_sym(h, "exprs");
	n = sizeof(expected) / sizeof(expected[0]);
	for (i = 0; i < n; i++) {
		sprintf(name, "expression %d", i);
		if (e[i] != expected[i]) {
			printf("     got %ld, expected %ld\n", e[i], expected[i]);
		}
		check(name, e[i] == expected[i]);
	}
	check("address in expression", e[n] == (long)dl_sym(h, "there") + 5);
	w = (short *)dl_sym(h, "exprw");
	b = (signed char *)dl_sym(h, "exprb");
	check("words", w[0] == 300 && w[1] == -7);
	check("bytes", b[0] == 5 && b[1] == -7);
	check("byte immediate", call0(h, "byteop") == 5);
	dl_close(h);
}

static void test_errors(void)
{
	dl_handle h;

	check_error("missing file", dl_open("none.o", 0), "none.o: cannot open");
	check_error("not an object", dl_open("t_dl.c", 0), "t_dl.c: not an object file");
	check_error("value out of range", open2("mrange.o", "mconst.o", 0),
		"mrange.o: value out of range: k300");
	h = dl_open("mrdata.o", 0);
	check("rdata is refused", h == NULL &&
		strncmp(dl_error(), "mrdata.o: unsupported section", 29) == 0);
	check_error("duplicate", open2("madd.o", "madd2.o", 0),
		"madd2.o: duplicate symbol: _add");
	h = open2("madd.o", "madd2.o", DL_FIRST_WINS);
	check("first wins", h != NULL && ((func2)dl_sym(h, "_add"))(1, 2) == 3);
	dl_close(h);
}

static void test_dependency(void)
{
	dl_handle a, b;

	a = dl_open("mhelp.o", 0);
	b = dl_open("mpc.o", 0);
	check("use another handle", a != NULL && b != NULL && call0(b, "start") == 42);
	check("close the used one first", dl_close(a) == 0);
	check("closed handle is invalid", dl_sym(a, "helper") == NULL);
	check("its code still works", call0(b, "start") == 42);
	check("closed module is not used again", dl_open("mpc.o", 0) == NULL);
	dl_close(b);
}

static void test_archive(void)
{
	dl_handle h;

	h = dl_open("tmods.a", 0);
	check("archive", h != NULL && call0(h, "start") == 42 &&
		((func2)dl_sym(h, "_add"))(5, 6) == 11);
	dl_close(h);
}

int main(int argc, char **argv)
{
	if (argc > 1 && chdir(argv[1]) != 0) {
		printf("cannot change to %s\n", argv[1]);
		return 1;
	}
	test_c_module();
	test_host();
	test_common();
	test_sections();
	test_expressions();
	test_errors();
	test_dependency();
	test_archive();
	printf("%d tests, %d failed\n", total, failed);
	return failed != 0;
}
