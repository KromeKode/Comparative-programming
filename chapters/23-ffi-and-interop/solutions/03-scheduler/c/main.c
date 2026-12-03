#define _POSIX_C_SOURCE 200809L  // for getline and strndup, from POSIX
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <agenda.h>

typedef struct {
    char *name;
    uint64_t every, times, done;
} Job;

static void *checked(void *p) {
    if (p == NULL) {
        fputs("ticker: out of memory\n", stderr);
        exit(1);
    }
    return p;
}

// The task, for every job: the context is the Job, which says which it is.
static void tick(Agenda *agenda, uint64_t now, void *context) {
    Job *job = context;
    job->done++;
    printf("%" PRIu64 " %s %" PRIu64 "/%" PRIu64 "\n", now, job->name, job->done, job->times);
    // A task can schedule more while the scheduler is running it.
    if (job->done < job->times && agenda_at(agenda, now + job->every, tick, job) != AGENDA_OK) {
        fputs("ticker: out of memory\n", stderr);
        exit(1);
    }
}

// Reads 1 to max_digits ASCII digits, the whole of text.
static bool number(const char *text, size_t length, size_t max_digits, uint64_t *value) {
    if (length == 0 || length > max_digits) return false;
    *value = 0;
    for (size_t i = 0; i < length; i++) {
        if (text[i] < '0' || text[i] > '9') return false;
        *value = *value * 10 + (uint64_t)(text[i] - '0');
    }
    return true;
}

// Reads "NAME START EVERY TIMES", with one space between each.
static bool parse(const char *line, Job *job, uint64_t *start) {
    const char *fields[4];
    size_t lengths[4];
    const char *p = line;
    for (int i = 0; i < 4; i++) {
        const char *space = strchr(p, ' ');
        size_t length = space ? (size_t)(space - p) : strlen(p);
        if ((i < 3) != (space != NULL) || length == 0) return false;
        fields[i] = p;
        lengths[i] = length;
        p += length + 1;
    }
    if (!number(fields[1], lengths[1], 9, start) ||
        !number(fields[2], lengths[2], 9, &job->every) ||
        !number(fields[3], lengths[3], 4, &job->times) || job->times == 0) {
        return false;
    }
    job->name = checked(strndup(fields[0], lengths[0]));
    job->done = 0;
    return true;
}

int main(void) {
    Job *jobs = NULL;
    uint64_t *starts = NULL;
    size_t count = 0;
    int status = 0;
    char *line = NULL;
    size_t size = 0;
    ssize_t length;
    for (long number = 1; (length = getline(&line, &size, stdin)) != -1; number++) {
        if (length > 0 && line[length - 1] == '\n') line[--length] = '\0';
        if (length > 0 && line[length - 1] == '\r') line[--length] = '\0';
        if (length == 0) continue;
        jobs = checked(realloc(jobs, (count + 1) * sizeof *jobs));
        starts = checked(realloc(starts, (count + 1) * sizeof *starts));
        if (strlen(line) != (size_t)length || !parse(line, &jobs[count], &starts[count])) {
            fprintf(stderr, "ticker: line %ld: expected NAME START EVERY TIMES\n", number);
            status = 1;
            continue;
        }
        count++;
    }
    free(line);
    // The jobs are scheduled once they're all read, since realloc may move them, and the
    // scheduler keeps pointers to them.
    Agenda *agenda = checked(agenda_new());
    for (size_t i = 0; i < count; i++) {
        if (agenda_at(agenda, starts[i], tick, &jobs[i]) != AGENDA_OK) checked(NULL);
    }
    uint64_t ran = agenda_run(agenda);
    printf("ran %" PRIu64 " tasks\n", ran);
    agenda_free(agenda);
    for (size_t i = 0; i < count; i++) free(jobs[i].name);
    free(jobs);
    free(starts);
    return status;
}
