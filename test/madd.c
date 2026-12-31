/* C module with common symbols */
int count;
int table[4];
static int hidden;

int add(int a, int b)
{
	count++;
	table[3] = a;
	hidden = b;
	return table[3] + hidden;
}
