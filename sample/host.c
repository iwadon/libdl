/* host.c - load plugin.o and call its function */
#include <stdio.h>
#include "dl.h"

static void host_print(const char *s)
{
	printf("[host] %s\n", s);
}

/* Names are those in the object file: C names begin with '_' */
static const dl_export exports[] = {
	{ "_host_print", (void *)host_print },
	{ NULL, NULL }
};

int main(int argc, char **argv)
{
	dl_handle h;
	int (*add)(int, int);
	int *count;

	if (dl_add_exports(exports) < 0) {
		printf("%s\n", dl_error());
		return 1;
	}
	h = dl_open(argc > 1 ? argv[1] : "plugin.o", 0);
	if (h == NULL) {
		printf("%s\n", dl_error());
		return 1;
	}
	add = (int (*)(int, int))dl_sym(h, "_add");
	count = (int *)dl_sym(h, "_count");
	if (add == NULL || count == NULL) {
		printf("%s\n", dl_error());
		dl_close(h);
		return 1;
	}
	printf("add(3, 4) = %d\n", add(3, 4));
	printf("count = %d\n", *count);
	dl_close(h);
	return 0;
}
