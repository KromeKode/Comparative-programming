// template: fills in templates such as "Dear {{name}}," with a C interface that any
// language can call. The library finds each {{name}}, and calls back into the caller's
// code for its value, so the values can come from anywhere: a table, a database, or a
// function. A name is an ASCII letter or "_", then letters, digits, and "_", and can
// have spaces around it inside the braces, as in {{ name }}.
#ifndef TEMPLATE_H
#define TEMPLATE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Where a callback writes a value. It's opaque, and valid only during the call.
typedef struct TemplateOutput TemplateOutput;

// Called once for each {{name}}, in order. The name is name_length bytes, without a
// '\0' after it, and context is whatever the caller passed to template_render, which
// the library doesn't look at. The callback writes the value with template_write, and
// returns 0, or returns anything else to stop, and template_render then fails with
// TEMPLATE_LOOKUP_FAILED.
typedef int (*TemplateLookup)(void *context, const char *name, size_t name_length,
                              TemplateOutput *out);

// Appends length bytes of text to the output. The library copies them.
void template_write(TemplateOutput *out, const char *text, size_t length);

enum {
    TEMPLATE_OK = 0,
    TEMPLATE_UNCLOSED = 1,       // "{{" with no "}}" after it on the same line
    TEMPLATE_BAD_NAME = 2,       // what's between the braces isn't a name
    TEMPLATE_LOOKUP_FAILED = 3,  // the callback returned something other than 0
    TEMPLATE_NO_MEMORY = 4,
};

// Where rendering stopped, and why. Lines and columns count from 1, and a column counts
// characters, not bytes. They point at the "{{" of the part that failed.
typedef struct {
    int code;
    uint32_t line;
    uint32_t column;
} TemplateError;

// Renders text, which is length bytes long and needn't end with '\0'. Returns the
// result, ending with '\0', and sets *result_length to its length without the '\0'.
// The result is the caller's, and it must give it to template_free. On a failure,
// returns NULL and fills in *error.
char *template_render(const char *text, size_t length, TemplateLookup lookup, void *context,
                      size_t *result_length, TemplateError *error);

// Frees a result of template_render. template_free(NULL) does nothing.
void template_free(char *result);

// A message for an error code. The string is static: the caller mustn't free it.
const char *template_error(int code);

#ifdef __cplusplus
}
#endif

#endif
