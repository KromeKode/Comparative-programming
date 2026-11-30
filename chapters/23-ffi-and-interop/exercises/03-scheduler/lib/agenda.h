// agenda: runs tasks in order of time, as an event loop or a simulation does, with an
// interface that any language can call. The times are whole numbers, of no particular
// unit, and the scheduler's clock jumps from each task's time to the next.
#ifndef AGENDA_H
#define AGENDA_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Agenda Agenda;

// A task, which the scheduler calls at its time, with the time, and with the context it
// was scheduled with, which the scheduler doesn't look at. A task may call agenda_at to
// schedule more, itself included, but mustn't call agenda_run or agenda_free.
typedef void (*AgendaTask)(Agenda *agenda, uint64_t now, void *context);

enum {
    AGENDA_OK = 0,
    AGENDA_PAST = 1,       // the time is before the scheduler's clock
    AGENDA_NO_MEMORY = 2,
};

// A new scheduler, with its clock at 0, or NULL if there's no memory. The caller owns
// it, and must give it to agenda_free.
Agenda *agenda_new(void);

// Frees the scheduler, and forgets the tasks that it hasn't run, without running them.
void agenda_free(Agenda *agenda);

// Schedules task to be called with context at time at. Tasks at the same time run in
// the order they were scheduled. The scheduler keeps task and context until it calls
// the task, or is freed, so they must stay valid that long.
int agenda_at(Agenda *agenda, uint64_t at, AgendaTask task, void *context);

// Runs the tasks, in order of time, until there are none left. Returns how many ran.
uint64_t agenda_run(Agenda *agenda);

#ifdef __cplusplus
}
#endif

#endif
