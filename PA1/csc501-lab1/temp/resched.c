/* resched.c  -  resched */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include<lab1.h>

unsigned long currSP;	/* REAL sp of current process */
extern int ctxsw(int, int, int, int);
/*-----------------------------------------------------------------------
 * resched  --  reschedule processor to highest priority ready process
 *
 * Notes:	Upon entry, currpid gives current process id.
 *		Proctab[currpid].pstate gives correct NEXT state for
 *			current process if other than PRREADY.
 *------------------------------------------------------------------------
 */

void aging_scheduler() {
	// first process in ready queue
	int current_process_id = q[rdyhead].qnext;

	// iterate the ready queue
	while (current_process_id != rdytail) {
		// if null process skip
		if (current_process_id == 0) {
			current_process_id = q[current_process_id].qnext;
			continue;
		}
		// read proctab entry and increase priority by 2
		register struct	pentry	*process_entry = &proctab[current_process_id];
		process_entry->pprio += 2;
		process_entry->newprio = process_entry->pprio;
		q[current_process_id].qkey += 2;
		current_process_id = q[current_process_id].qnext;
	}
}

int get_max_goodness_process_id() {
	int max = -1;
	int max_goodness_process_id = -1;
	int current = q[rdyhead].qnext;

	// iterate ready queue
	while(current != rdytail) {
		struct pentry *process_entry = &proctab[current];
		// check if process is scheduled in current epoch
		if (process_entry->pstate == PRREADY && process_entry->scheduled_in_current_epoch == TRUE) {
			int goodness;			
			// if counter expired, goodness is 0
			if (process_entry->counter <= 0) {
				goodness = 0;
			} else {
				// goodness is counter + priority
				goodness = process_entry->counter + process_entry->pprio;
			}
			// update max goodness and process id
			if(max <= goodness) {
				max = goodness;
				max_goodness_process_id = current;
			}
		}
		current = q[current].qnext;
	}
	if (max_goodness_process_id == -1) {
		return 0;
	}
	return max_goodness_process_id;
}

void start_new_epoch() {
    int current = q[rdyhead].qnext;
	int i;
	//check if is there new priority, if yes update the current priority and re insert in ready queue
	for (i=1; i < NPROC; i++) {
		struct pentry *process_entry = &proctab[i];
		if (process_entry->pprio != process_entry->newprio) {
			process_entry->pprio = process_entry->newprio;
			if(process_entry->pstate == PRREADY) {
				dequeue(i);
				insert(i, rdyhead, process_entry->pprio);
			}
		}
	}

	// iterate readt queue
	while(current != rdytail) {
		struct pentry *process_entry = &proctab[current];
		if (process_entry->pstate != PRFREE) {
			// set each process in ready queue to current epoch
			process_entry->scheduled_in_current_epoch = TRUE;
			// calculate quantum
			process_entry->time_quantum = process_entry->pprio + (process_entry->counter / 2);
			if(process_entry->counter <= 0) {
				process_entry->counter = process_entry->pprio;
			}
		}
		current = q[current].qnext;	
	}
}

int check_new_epoch_start() {
	int current = q[rdyhead].qnext;
	// iterate ready queue
	while(current != rdytail) {
		struct pentry *process_entry = &proctab[current];
		// if scheduled in currenr epoch and has counter > 0, dont start new epoch
		if (current != 0 && process_entry->scheduled_in_current_epoch == TRUE && process_entry->counter > 0) {
			return -1;
		}
		current = q[current].qnext;	
	}
	// start new epoch
	return 0;
}

int resched()
{
	register struct	pentry	*optr;	/* pointer to old process entry */
	register struct	pentry	*nptr;	/* pointer to new process entry */

	switch(getschedclass()) {
		case AGESCHED:
			aging_scheduler();
			/* no switch needed if current process priority higher than next*/
			if ( ( (optr= &proctab[currpid])->pstate == PRCURR) &&
			(lastkey(rdytail)<optr->pprio)) {
				return(OK);
			}
			
			/* force context switch */

			if (optr->pstate == PRCURR) {
				optr->pstate = PRREADY;
				insert(currpid,rdyhead,optr->pprio);
			}

			/* remove highest priority process at end of ready list */

			nptr = &proctab[ (currpid = getlast(rdytail)) ];
			nptr->pstate = PRCURR;		/* mark it currently running	*/
			#ifdef	RTCLOCK
				preempt = QUANTUM;		/* reset preemption counter	*/
			#endif
			
			ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);
			
			/* The OLD process returns here when resumed. */
			return OK;

			break;
		case LINUXSCHED:
			optr = &proctab[currpid];
			if (optr->pstate == PRCURR && currpid != 0) {
				// if preempt <= 0, update counter to 0 and schedule in next epoch
				if(preempt <= 0) {
					optr->scheduled_in_current_epoch = FALSE;
					optr->counter = 0;
				}
				// else update counter with preempt
				else {
					optr->counter = preempt;
					optr->scheduled_in_current_epoch = TRUE;
				}
				// update and reinsert in ready queue, to reconsider this process in goodness calcuation
				optr->pstate = PRREADY;
				insert(currpid, rdyhead, optr->pprio);
			}
			if(check_new_epoch_start() == 0) {
				start_new_epoch();
			}
			int max_goodness_process_id = get_max_goodness_process_id();
			// no context switch needed
			if (max_goodness_process_id == currpid) {
				optr->pstate = PRCURR;
				dequeue(currpid);
				#ifdef	RTCLOCK
					preempt = optr->counter;		/* reset preemption counter	*/
				#endif
				return(OK);
			}
			// force context switch
			nptr = &proctab[max_goodness_process_id];
			dequeue(max_goodness_process_id); 
			currpid = max_goodness_process_id;
			nptr->pstate = PRCURR;
			if(max_goodness_process_id == NULLPROC) {
				// for null proc, quantum is fixed
				#ifdef	RTCLOCK
					preempt = QUANTUM;		/* reset preemption counter	*/
				#endif
			} else {
				// update preempt with counter
				#ifdef	RTCLOCK
					preempt = nptr->counter;		/* reset preemption counter	*/
				#endif
			}

			ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);
			
			return OK;
			break;
		default:
			/* no switch needed if current process priority higher than next*/
			if ( ( (optr= &proctab[currpid])->pstate == PRCURR) &&
			(lastkey(rdytail)<optr->pprio)) {
				return(OK);
			}
			
			/* force context switch */

			if (optr->pstate == PRCURR) {
				optr->pstate = PRREADY;
				insert(currpid,rdyhead,optr->pprio);
			}

			/* remove highest priority process at end of ready list */

			nptr = &proctab[ (currpid = getlast(rdytail)) ];
			nptr->pstate = PRCURR;		/* mark it currently running	*/
			#ifdef	RTCLOCK
				preempt = QUANTUM;		/* reset preemption counter	*/
			#endif
			
			ctxsw((int)&optr->pesp, (int)optr->pirmask, (int)&nptr->pesp, (int)nptr->pirmask);
			
			/* The OLD process returns here when resumed. */
			return OK;
	}
}
