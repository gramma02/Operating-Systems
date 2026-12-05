#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>



int main(int argc, char *argv[]) 
{
	long total_free_mem = 0;
    	long free_mem = 0;
	int i;

	printf("  Freed memory: \n");	
	for (i = 0; i < 15; i++) 
    	{
		free_mem = syscall(__NR_slob_get_total_free_mem);

        	printf("%25ld\n", free_mem);

		total_free_mem = total_free_mem + free_mem;
	}
	
	printf("////////// RESULTS //////////\n");
	printf("TOTAL MEM FREE:\n");
	printf("%25ld\n", total_free_mem);
	printf("AVERAGE MEM FREE:\n");
	printf("%25ld\n", total_free_mem / 15);

	return 0;
}

