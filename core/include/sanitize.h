#ifndef SANITIZE_H
#define SANITIZE_H

#include <stddef.h>

void sanitize_string(char *buf, size_t size);
size_t sanitize_text(char *buf, size_t len);
int parse_positive_int(const char *s);

#endif
