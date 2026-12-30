#include "sanitize.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void sanitize_string(char *buf, size_t size) {
    if (size == 0) return;
    size_t write = 0;
    for (size_t read = 0; read < size && buf[read] != '\0'; read++) {
        unsigned char c = (unsigned char)buf[read];
        if (c == '\t') { buf[write++] = buf[read]; continue; }
        if (c < 32 || c == 0x7F) continue;
        if (c == 0xC2 && read + 1 < size) {
            unsigned char n = (unsigned char)buf[read + 1];
            if (n >= 0x80 && n <= 0x9F) { read++; continue; }
        }
        buf[write++] = buf[read];
    }
    if (write < size) buf[write] = '\0';
    else buf[size - 1] = '\0';
}

size_t sanitize_text(char *buf, size_t len) {
    size_t write = 0;
    for (size_t read = 0; read < len; read++) {
        unsigned char c = (unsigned char)buf[read];
        if (c == '\n' || c == '\t') { buf[write++] = buf[read]; continue; }
        if (c < 32 || c == 0x7F) continue;
        if (c == 0xC2 && read + 1 < len) {
            unsigned char n = (unsigned char)buf[read + 1];
            if (n >= 0x80 && n <= 0x9F) { read++; continue; }
        }
        buf[write++] = buf[read];
    }
    buf[write] = '\0';
    return write;
}

int parse_positive_int(const char *s) {
    if (!s || s[0] == '\0') return 0;

    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (end == s || *end != '\0') return 0;
    if (val < 0) return 0;
    if (val > 1000000) return 0;

    return (int)val;
}
