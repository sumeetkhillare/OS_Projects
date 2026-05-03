/* chprio.c - chprio */

#include <conf.h>
#include <kernel.h>
#include <proc.h>
#include <q.h>
#include <stdio.h>
#include <lab1.h>
/*------------------------------------------------------------------------
 * chprio  --  change the scheduling priority of a process
 *------------------------------------------------------------------------
 */
SYSCALL chprio(int pid, int newprio)
{
	STATWORD ps;    
	struct	pentry	*pptr;

	disable(ps);
	if (isbadpid(pid) || newprio<=0 ||
	    (pptr = &proctab[pid])->pstate == PRFREE) {
		restore(ps);
		return(SYSERR);
	}
	// for linux sched, this new prio will be used in next epoch
	pptr->newprio = newprio;

	// for aging sched, re-insert process with updated priority
	if (getschedclass() == AGESCHED) {
		pptr->pprio = newprio;
		dequeue(pid);
		insert(pid, rdyhead, newprio);
	}
	// for default case, just update priority
	else if (getschedclass()== DEFAULT_SCHED) {
		pptr->newprio = newprio;
	}
	
	restore(ps);
	return(newprio);
}
