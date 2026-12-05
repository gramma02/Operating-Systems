#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <stdlib.h>

int main (void)
{
	long total_free = 0;
	long total_alloc = 0;
	char *c[10];

	for(int i=0; i<10; i++)
	{
		c[i] = (char*)malloc(i*1024*sizeof(char));
		sleep(1);
		total_alloc = total_alloc + syscall(__NR_slob_get_total_alloc_mem);
		total_free = total_free + syscall(__NR_slob_get_total_free_mem);
	}

		

	printf("Free: %25ld\n", total_free);
        printf("Allocated: %25ld\n", total_alloc);

        
}

