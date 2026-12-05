#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]){

	int *array;
	int i;
	
	for(i = 0; i < 1000000; i++)
    {
		array = (int*)malloc(10*sizeof(int));

		if(array == NULL)
			printf("MALLOC FAILED\n");
		
	}
	
	return 0;
}

