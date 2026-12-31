/* plugin.c - a module loaded by host.c */
extern void host_print(const char *s);

int count;

int add(int a, int b)
{
	count++;
	host_print("add() was called");
	return a + b;
}
