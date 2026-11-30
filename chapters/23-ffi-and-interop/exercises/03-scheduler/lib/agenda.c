// agenda: runs tasks in order of time. See agenda.h.
#include "agenda.h"

#include <stdbool.h>
#include <stdlib.h>

typedef struct {
    uint64_t at, order;  // order: how many tasks were scheduled before this one
    AgendaTask task;
    void *context;
} Entry;

// A binary heap of entries, the earliest first.
struct Agenda {
    Entry *heap;
    size_t count, capacity;
    uint64_t now, scheduled;
};

static bool before(const Entry *a, const Entry *b) {
    return a->at != b->at ? a->at < b->at : a->order < b->order;
}

Agenda *agenda_new(void) { return calloc(1, sizeof(Agenda)); }

void agenda_free(Agenda *agenda) {
    if (agenda == NULL) return;
    free(agenda->heap);
    free(agenda);
}

int agenda_at(Agenda *agenda, uint64_t at, AgendaTask task, void *context) {
    if (at < agenda->now) return AGENDA_PAST;
    if (agenda->count == agenda->capacity) {
        size_t capacity = agenda->capacity ? 2 * agenda->capacity : 16;
        Entry *grown = realloc(agenda->heap, capacity * sizeof *grown);
        if (grown == NULL) return AGENDA_NO_MEMORY;
        agenda->heap = grown;
        agenda->capacity = capacity;
    }
    Entry entry = {at, agenda->scheduled++, task, context};
    size_t i = agenda->count++;
    while (i > 0 && before(&entry, &agenda->heap[(i - 1) / 2])) {
        agenda->heap[i] = agenda->heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    agenda->heap[i] = entry;
    return AGENDA_OK;
}

static Entry pop(Agenda *agenda) {
    Entry first = agenda->heap[0];
    Entry last = agenda->heap[--agenda->count];
    size_t i = 0;
    for (;;) {
        size_t child = 2 * i + 1;
        if (child >= agenda->count) break;
        if (child + 1 < agenda->count && before(&agenda->heap[child + 1], &agenda->heap[child])) {
            child++;
        }
        if (!before(&agenda->heap[child], &last)) break;
        agenda->heap[i] = agenda->heap[child];
        i = child;
    }
    agenda->heap[i] = last;
    return first;
}

uint64_t agenda_run(Agenda *agenda) {
    uint64_t ran = 0;
    while (agenda->count > 0) {
        // The entry comes off the heap before its task runs, so that the task can
        // schedule more, which changes the heap.
        Entry entry = pop(agenda);
        agenda->now = entry.at;
        entry.task(agenda, entry.at, entry.context);
        ran++;
    }
    return ran;
}
