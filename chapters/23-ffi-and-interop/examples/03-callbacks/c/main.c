// Fills in a template. The input starts with values, one name=value on each line, and
// after the first blank line is the template, in which each {{name}} is replaced with
// its value, by the C library template, which calls back into this program for each
// one. A mistake gets a message on stderr, with its line and column, and the exit
// status is then 1.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <template.h>

typedef struct {
    const char *name, *value;
    size_t name_length, value_length;
} Value;

// What the callback needs, which template_render passes it as a void *: the values,
// and room to say which name had no value.
typedef struct {
    const Value *values;
    size_t count;
    const char *missing;
    size_t missing_length;
} Context;

// The callback. C can't tell what context points at, so it's cast back to the type
// that main passed. Later values win, so the search goes from the end.
static int lookup(void *context, const char *name, size_t name_length, TemplateOutput *out) {
    Context *c = context;
    for (size_t i = c->count; i-- > 0;) {
        const Value *v = &c->values[i];
        if (v->name_length == name_length && memcmp(v->name, name, name_length) == 0) {
            template_write(out, v->value, v->value_length);
            return 0;
        }
    }
    c->missing = name;
    c->missing_length = name_length;
    return 1;
}

static char *read_all(FILE *in, size_t *length) {
    size_t capacity = 4096;
    char *text = malloc(capacity);
    *length = 0;
    for (size_t n; text != NULL && (n = fread(text + *length, 1, capacity - *length, in)) > 0;) {
        *length += n;
        if (*length == capacity) {
            char *grown = realloc(text, capacity *= 2);
            if (grown == NULL) free(text);
            text = grown;
        }
    }
    return text;
}

int main(void) {
    size_t length;
    char *input = read_all(stdin, &length);
    if (input == NULL) {
        fputs("render: out of memory\n", stderr);
        return 1;
    }
    // The values, as pointers into the input, up to the first blank line.
    Value *values = malloc((length / 2 + 1) * sizeof *values);
    size_t count = 0, at = 0;
    uint32_t lines = 0;  // the number of lines before the template
    int status = 0;
    while (at < length && values != NULL) {
        char *newline = memchr(input + at, '\n', length - at);
        size_t end = newline ? (size_t)(newline - input) : length;
        size_t next = newline ? end + 1 : length;
        lines++;
        if (end > at && input[end - 1] == '\r') end--;
        if (end == at) {
            at = next;
            break;
        }
        char *equals = memchr(input + at, '=', end - at);
        if (equals == NULL) {
            fprintf(stderr, "render: line %" PRIu32 ": expected name=value\n", lines);
            status = 1;
        } else {
            values[count++] = (Value){input + at, equals + 1, (size_t)(equals - (input + at)),
                                      (size_t)(input + end - equals - 1)};
        }
        at = next;
    }
    if (values == NULL) {
        fputs("render: out of memory\n", stderr);
        return 1;
    }
    if (status == 0) {
        Context context = {values, count, NULL, 0};
        TemplateError error;
        size_t result_length;
        char *result = template_render(input + at, length - at, lookup, &context,
                                       &result_length, &error);
        if (result != NULL) {
            fwrite(result, 1, result_length, stdout);
            template_free(result);
        } else if (error.code == TEMPLATE_LOOKUP_FAILED) {
            fprintf(stderr,
                    "render: line %" PRIu32 ", column %" PRIu32 ": no value for \"%.*s\"\n",
                    lines + error.line, error.column, (int)context.missing_length,
                    context.missing);
            status = 1;
        } else {
            fprintf(stderr, "render: line %" PRIu32 ", column %" PRIu32 ": %s\n",
                    lines + error.line, error.column, template_error(error.code));
            status = 1;
        }
    }
    free(values);
    free(input);
    return status;
}
