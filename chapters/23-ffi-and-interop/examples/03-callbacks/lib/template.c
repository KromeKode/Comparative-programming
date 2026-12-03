// template: fills in templates with values from a callback. See template.h.
#include "template.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// The output so far, which grows as it's written. A failed allocation is remembered, and
// reported when rendering ends, since template_write returns nothing.
struct TemplateOutput {
    char *text;
    size_t length, capacity;
    bool out_of_memory;
};

void template_write(TemplateOutput *out, const char *text, size_t length) {
    if (out->out_of_memory || length == 0) return;
    if (out->length + length + 1 > out->capacity) {
        size_t capacity = out->capacity ? out->capacity : 64;
        while (out->length + length + 1 > capacity) capacity *= 2;
        char *grown = realloc(out->text, capacity);
        if (grown == NULL) {
            out->out_of_memory = true;
            return;
        }
        out->text = grown;
        out->capacity = capacity;
    }
    memcpy(out->text + out->length, text, length);
    out->length += length;
}

static bool is_name_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool is_name_char(char c) { return is_name_start(c) || (c >= '0' && c <= '9'); }

// The line and column of text[at], counting a character at each byte that isn't a
// UTF-8 continuation byte, 10xxxxxx.
static void position(const char *text, size_t at, TemplateError *error) {
    uint32_t line = 1, column = 1;
    for (size_t i = 0; i < at; i++) {
        if (text[i] == '\n') {
            line++;
            column = 1;
        } else if (((unsigned char)text[i] & 0xC0) != 0x80) {
            column++;
        }
    }
    error->line = line;
    error->column = column;
}

static char *fail(TemplateOutput *out, int code, const char *text, size_t at,
                  TemplateError *error) {
    free(out->text);
    error->code = code;
    position(text, at, error);
    return NULL;
}

char *template_render(const char *text, size_t length, TemplateLookup lookup, void *context,
                      size_t *result_length, TemplateError *error) {
    TemplateOutput out = {NULL, 0, 0, false};
    size_t i = 0;
    while (i < length) {
        // Copy up to the next "{{", or the end.
        size_t start = i;
        while (i < length && !(text[i] == '{' && i + 1 < length && text[i + 1] == '{')) i++;
        template_write(&out, text + start, i - start);
        if (i == length) break;
        size_t open = i;
        i += 2;
        // Find "}}" on the same line.
        size_t close = i;
        while (close < length && text[close] != '\n' &&
               !(text[close] == '}' && close + 1 < length && text[close + 1] == '}')) {
            close++;
        }
        if (close >= length || text[close] == '\n') {
            return fail(&out, TEMPLATE_UNCLOSED, text, open, error);
        }
        size_t name = i, end = close;
        while (name < end && text[name] == ' ') name++;
        while (end > name && text[end - 1] == ' ') end--;
        bool ok = name < end && is_name_start(text[name]);
        for (size_t k = name; ok && k < end; k++) ok = is_name_char(text[k]);
        if (!ok) return fail(&out, TEMPLATE_BAD_NAME, text, open, error);
        if (lookup(context, text + name, end - name, &out) != 0) {
            return fail(&out, TEMPLATE_LOOKUP_FAILED, text, open, error);
        }
        i = close + 2;
    }
    // template_write leaves room for a '\0' at the end, so that the result is a C string
    // too. When nothing was written, there's no memory yet to put it in.
    if (out.text == NULL && !out.out_of_memory) {
        out.text = malloc(1);
        out.out_of_memory = out.text == NULL;
    }
    if (out.out_of_memory) return fail(&out, TEMPLATE_NO_MEMORY, text, 0, error);
    out.text[out.length] = '\0';
    *result_length = out.length;
    return out.text;
}

void template_free(char *result) { free(result); }

const char *template_error(int code) {
    switch (code) {
        case TEMPLATE_OK: return "no error";
        case TEMPLATE_UNCLOSED: return "\"{{\" without \"}}\"";
        case TEMPLATE_BAD_NAME: return "not a name";
        case TEMPLATE_LOOKUP_FAILED: return "no value";
        case TEMPLATE_NO_MEMORY: return "out of memory";
        default: return "unknown error";
    }
}
