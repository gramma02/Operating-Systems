/*
THIS PROGRAM TAKES AS AN INPUT THE VM OUTPUT AND IT SHOWS THE
FINISH TIME OF ALL THE PROCESSES THAT DID RUN IN THE VM. IT ALSO
CALCULATES THE AVERAGE COMPLETION TIME. NOTE THAT THE LAST PROCCES
FINISHED MESSAGE IS REFERING T THE KILLING OF THE INIT PROCESS AND THE 
TIME WRITEN NEXT TO IT IS NOR VALID NOR TAKEN INTO CONSIDERATION FOR THE AVG.
*/


#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>


int main()
{

    char str[512]={'\0'};
    int fin_time = 0;
    int i = 0;
    int j = 0;
    int calc = 0;
    char car = 'c';

    scanf("%s", str);    

    //printf("str = %s\n", str);

     
    while(strcmp(str, "###-Sending") != 0)
    {
        //printf("str = %s\n", str);

        scanf("%s\n", str);


        if(strcmp(str, "###-Process:") == 0)
		{
			char  process[64];
        	scanf("%s\n", process);
        	scanf("%s\n", str);
        	scanf("%s\n", str);
        	scanf("%s\n", str);
			if(strcmp("down-###", str) != 0){
				continue;
				
			}
			

            j = 0;
            car = 'c';
            while(car != '\n')
            {
                scanf("%c", &car);
                //printf(".%c", car);
                if(car == '/')
                {
                    if(j == 1)
                        scanf("%d", &fin_time);
                    else
                        j++;
                } 
            }
          
            printf("prccess %s finished in %dms\n\n",process, fin_time);
            
            calc = calc + fin_time ;
            i++;
        }

    }
    //LAST TIME IT CALCULATED WAS DURING THE KILLING OF INIT
    //SO WE DNT WANT TO CALCULATE SOMETHING THAT MOMEMT
    //calc = calc - fin_time;
    //i--;

    printf("Average Completion Time =  %lf", (double)calc / (double)i);

    return 0;

}
