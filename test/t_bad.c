/*
 * t_bad.c - tests with damaged input and many repetitions
 *
 * The first argument is the directory of the modules. A second argument of
 * 1, 2 or 3 runs only that part.
 */
#include <stdio.h>
#include <stdlib.h>
#include "dl.h"

extern int chdir(); /* its header differs between LIBC and XC */

typedef int (*func2)(int, int);

static int failed = 0;

static void check(const char *name, int ok)
{
	if (!ok) {
		failed++;
	}
	printf("%s %s\n", ok ? "ok  " : "FAIL", name);
}

static char *read_all(const char *path, long *size)
{
	FILE *fp;
	char *p;

	fp = fopen(path, "rb");
	if (fp == NULL) {
		return NULL;
	}
	fseek(fp, 0L, 2);
	*size = ftell(fp);
	fseek(fp, 0L, 0);
	p = (char *)malloc((size_t)*size);
	if (p != NULL) {
		fread(p, 1, (size_t)*size, fp);
	}
	fclose(fp);
	return p;
}

static int still_works(const char *image, long size)
{
	dl_handle h;
	int ok;

	h = dl_open_mem(image, (unsigned long)size, 0);
	ok = h != NULL && ((func2)dl_sym(h, "_add"))(1, 1) == 2;
	dl_close(h);
	return ok;
}

static void test_truncated(char *image, long size)
{
	long i;
	int bad;
	dl_handle h;

	bad = 0;
	for (i = 0; i < size; i++) {
		h = dl_open_mem(image, (unsigned long)i, 0);
		if (h != NULL) {
			bad++;
			dl_close(h);
		}
	}
	check("truncated objects are refused", bad == 0);
	check("loader works after them", still_works(image, size));
}

/* Damaged objects may load or not, but must not crash the loader */
static void test_damaged(char *image, long size)
{
	long i;
	int bit;

	for (i = 0; i < size; i++) {
		for (bit = 0; bit < 8; bit += 3) {
			image[i] ^= 1 << bit;
			dl_close(dl_open_mem(image, (unsigned long)size, 0));
			image[i] ^= 1 << bit;
		}
	}
	check("survives damaged objects", still_works(image, size));
}

static void test_leak(void)
{
	int i, ok;
	dl_handle h;

	ok = 1;
	for (i = 0; i < 300 && ok; i++) {
		h = dl_open("tmods.a", 0);
		if (h == NULL) {
			ok = 0;
		}
		dl_close(h);
		dl_open("mrange.o", 0); /* fails halfway */
	}
	check("repeated open and close", ok);
}

int main(int argc, char **argv)
{
	char *image;
	long size;
	int part;

	if (argc > 1 && chdir(argv[1]) != 0) {
		printf("cannot change to %s\n", argv[1]);
		return 1;
	}
	part = argc > 2 ? atoi(argv[2]) : 0;
	image = read_all("madd.o", &size);
	if (image == NULL) {
		printf("cannot read madd.o\n");
		return 1;
	}
	if (part == 0 || part == 1) {
		test_truncated(image, size);
	}
	if (part == 0 || part == 2) {
		test_damaged(image, size);
	}
	if (part == 0 || part == 3) {
		test_leak();
	}
	free(image);
	printf("%d failed\n", failed);
	return failed != 0;
}
