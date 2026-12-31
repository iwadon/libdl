/*
 * dl.h - run-time loader and linker for Human68k object files
 *
 * Symbol names are always the names stored in the object file. The library
 * never adds or removes a leading '_', so a C function add() is "_add".
 */
#ifndef DL_H
#define DL_H

/* Flags for dl_open(), dl_open_files() and dl_open_mem() */
#define DL_FIRST_WINS 1 /* keep the first of duplicate definitions */

typedef struct dl_unit *dl_handle;

/* A function or variable of the host program that modules may refer to */
typedef struct {
	const char *name;
	void *addr;
} dl_export;

/*
 * Make host symbols visible to modules opened later. The table ends with a
 * NULL name and must stay valid while modules are being opened.
 * Returns 0, or -1 on error.
 */
int dl_add_exports(const dl_export *table);

/*
 * Load and link an object file (.o) or every member of an archive (.a).
 * Returns NULL on error.
 */
dl_handle dl_open(const char *path, int flags);

/* The same for several files, linked together. paths ends with NULL. */
dl_handle dl_open_files(const char *const *paths, int flags);

/* The same for an image in memory, which may be freed after the call. */
dl_handle dl_open_mem(const void *image, unsigned long size, int flags);

/*
 * Return the address of a symbol defined by the modules of a handle, or NULL.
 */
void *dl_sym(dl_handle handle, const char *name);

/*
 * Close a handle. The memory is released once no other open module refers
 * to it. Returns 0, or -1 if the handle is not open.
 */
int dl_close(dl_handle handle);

/* Describe the last error. */
const char *dl_error(void);

#endif
