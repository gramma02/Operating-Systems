/* schedule.c
 * This file contains the primary logic for the 
 * scheduler.
 */
#include "schedule.h"
#include "macros.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "list.h"
#include "privatestructs.h"

#define NEWTASKSLICE (NS_TO_JIFFIES(100000000))
#define a 0.5

/* Local Globals
 * rq - This is a pointer to the runqueue that the scheduler uses.
 * current - A pointer to the current running task.
 */
struct runqueue *rq;
struct task_struct *current;

/* External Globals
 * jiffies - A discrete unit of time used for scheduling.
 *			 There are HZ jiffies in a second, (HZ is 
 *			 declared in macros.h), and is usually
 *			 1 or 10 milliseconds.
 */
extern long long jiffies;
extern struct task_struct *idle;

/*-----------------Initilization/Shutdown Code-------------------*/
/* This code is not used by the scheduler, but by the virtual machine
 * to setup and destroy the scheduler cleanly.
 */
 
 /* initscheduler
  * Sets up and allocates memory for the scheduler, as well
  * as sets initial values. This function should also
  * set the initial effective priority for the "seed" task 
  * and enqueu it in the scheduler.
  * INPUT:
  * newrq - A pointer to an allocated rq to assign to your
  *			local rq.
  * seedTask - A pointer to a task to seed the scheduler and start
  * the simulation.
  */
void initschedule(struct runqueue *newrq, struct task_struct *seedTask)
{
	seedTask->next = seedTask->prev = seedTask;
	newrq->head = seedTask;
	newrq->nr_running++;

}

/* killschedule
 * This function should free any memory that 
 * was allocated when setting up the runqueu.
 * It SHOULD NOT free the runqueue itself.
 */
void killschedule()
{
	//printf("KILLING THE SCHEDULER\n");
	return;
}


void print_rq () {
	struct task_struct *curr;
	
	printf("Rq: \n");
	curr = rq->head;
	if (curr)
		printf("%p", curr);
	while(curr->next != rq->head) {
		curr = curr->next;
		printf(", %p", curr);
	};
	printf("\n");
}

/*-------------Scheduler Code Goes Below------------*/
/* This is the beginning of the actual scheduling logic */

/* schedule
 * Gets the next task in the queue
 */
void schedule()
{
	static struct task_struct *nxt = NULL;
	struct task_struct *curr;
	
//	printf("In schedule\n");
//	print_rq();
	
	current->need_reschedule = 0; /* Always make sure to reset that, in case *
								   * we entered the scheduler because current*
								   * had requested so by setting this flag   */

	//CURRENT PROCCESS LOGISTICS
	current->exitCPU = sched_clock();
	current->burst = current->burst + (current->exitCPU - current->enterCPU);
	current->enterRQ = sched_clock();
	current->exp_burst = (double)(current->burst + a * (current->exp_burst)) / ((double)(1+a));
	
	if (rq->nr_running == 1) 
	{
		context_switch(rq->head);
		nxt = rq->head->next;
	}
	else 
	{	//HERE WE NEED TO ADD THE MECHANISM BY WITCH WE DESIDE NEXT TASK
		//DONT FORTGET TO CHECK INSIDE GOODNESS FUNC

		//nxt = find_min_goodness();				
		nxt = find_min_exp_burst(); 		

		curr = nxt;
		nxt = nxt->next;
		if (nxt == rq->head)    /* Do this to always skip init at the head */
			nxt = nxt->next;	/* of the queue, whenever there are other  */
								/* processes available					   */
		context_switch(curr);
		curr->enterCPU = sched_clock();
		//printf("SCHEDULIIING!!!\n");
		//print_rq();

	}
}


/* sched_fork
 * Sets up schedule info for a newly forked task
 */
void sched_fork(struct task_struct *p)
{	
	p->time_slice = 100;

	//INITIALLIZATIONS
	p->enterRQ = 0;
	p->enterCPU = 0;
	p->exp_burst = 0;
	p->burst = 0;
	p->goodness = 0;
	//printf("FORKING TASK\n");
}

/* scheduler_tick
 * Updates information and priority
 * for the task that is currently running.
 */
void scheduler_tick(struct task_struct *p)
{
	schedule();
}

/* wake_up_new_task
 * Prepares information for a task
 * that is waking up for the first time
 * (being created).
 */
void wake_up_new_task(struct task_struct *p)
{	
	p->next = rq->head->next;
	p->prev = rq->head;
	p->next->prev = p;
	p->prev->next = p;
	
	rq->nr_running++;

	//TIME THAT PROCCES IS READY AGAIN AND WAITING
	p->enterRQ = sched_clock();
	//printf("WAKING UP TASK\n");
}

/* activate_task
 * Activates a task that is being woken-up
 * from sleeping.
 */
void activate_task(struct task_struct *p)
{
	p->next = rq->head->next;
	p->prev = rq->head;
	p->next->prev = p;
	p->prev->next = p;
	
	rq->nr_running++;

	//TIME THAT PROCCES IS ACTIVATED AND IS WAITING
	p->enterRQ = sched_clock();
	//printf("ACTIVATING TASK\n");
}

/* deactivate_task
 * Removes a running task from the scheduler to
 * put it to sleep.
 */
void deactivate_task(struct task_struct *p)
{
	p->prev->next = p->next;
	p->next->prev = p->prev;
	p->next = p->prev = NULL; /* Make sure to set them to NULL *
							   * next is checked in cpu.c      */

	rq->nr_running--;
	//printf("DEACTIVATING TASK\n");
}

//FIND MAX WAITING IN RQ
unsigned long long find_max_waitingRQ()
{
	
	struct task_struct *p;
	unsigned long long max_waitingRQ;
	unsigned long long exact_moment = sched_clock();	
	//exact_moment is used to store the moment the the function was called.
	//The calculation is done using this variable and not real time
	//cause the moment for its node's calculation differs

	p = rq->head->next;	
	while(p != rq->head) 
	{
		if(current->thread_info->id == p->thread_info->id)
		{	
			p = p->next;
			continue;
		}
		else if(exact_moment - p->enterRQ > max_waitingRQ)
			max_waitingRQ = exact_moment - p->enterRQ;

		p = p->next;
	}
	return (max_waitingRQ);
}

//FINDING THE MIN EXP BURST
struct task_struct *find_min_exp_burst()
{
	struct task_struct *p,*found;
	unsigned long long min_burst;

	p = rq->head->next;
	min_burst = p->exp_burst;
	found = p;
	//found = NULL;
	p = p->next;

	while(p != rq->head) 
	{
		if(p->exp_burst < min_burst)
		{
			found = p;
			min_burst = p->exp_burst;
		}
		p = p->next;
	}
	return (found);
}

//GOODNESS CALCULATOR
struct task_struct *find_min_goodness()
{

	struct task_struct *p,*found;
	double min_exp_burst;

	//COMMENT THE NEXT THREE LINES TO USE THE "HALF" GOODNESS
	
	double max_waitingRQ;
	unsigned long long exact_moment = sched_clock();
	max_waitingRQ = find_max_waitingRQ();
	
	min_exp_burst = find_min_exp_burst()->exp_burst;

	p = rq->head->next;
	found = p;
	while(p != rq->head) 
	{
		//WITH THE WAIT FACTOR. COMMENT IF ELSE FOR "HALF" GOODNESS
		
		if(current->thread_info->id == p->thread_info->id)  //checkif thread is running right now
			p->goodness = ((1 + p->exp_burst)/(1+min_exp_burst))*((1+max_waitingRQ));
		else
			p->goodness = ((1 + p->exp_burst)/(1+min_exp_burst))*((1+max_waitingRQ)/(1+((double) exact_moment - (double) p->enterRQ)));
		

		//WITHOUT THE WAIT FACTOR. COMENT NEXT LINE FOR COMPLETE GOODNESS
		//p->goodness = ((1 + p->exp_burst)/(1+min_exp_burst));

		//after every calculation we check for the smallest goodness
		if (p->goodness < found->goodness)
			found  = p;
		
		p = p->next;
	}
	return (found);
}

