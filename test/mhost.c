/* calls a function and reads a variable of the host */
extern int host_twice(int n);
extern int host_value;

int use_host(void)
{
	return host_twice(host_value);
}
