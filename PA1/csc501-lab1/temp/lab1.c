#include<lab1.h>

int current_sched_class;


void setschedclass(int sched_class) {
    if (sched_class != 1 && sched_class != 2) {
        current_sched_class = DEFAULT_SCHED;
    } else { 
        current_sched_class = sched_class;
    }
}

int getschedclass() { 
    return current_sched_class;
}