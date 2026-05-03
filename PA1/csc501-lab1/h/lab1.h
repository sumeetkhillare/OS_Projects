#define AGESCHED 1 
#define LINUXSCHED 2
#define DEFAULT_SCHED 0

extern int current_sched_class; 

extern void setschedclass(int);

extern int getschedclass();