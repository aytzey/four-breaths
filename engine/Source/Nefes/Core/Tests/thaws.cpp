#ifdef NEFES_TESTS
#include "Village.h"

/** One year of rain, snow and river in two more valleys; seasons.cpp has the others. */
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	fields(1, 3);
	return Wrong != 0;
}
#endif
