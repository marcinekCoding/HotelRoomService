#ifndef STORAGE_H
#define STORAGE_H

#include "room.h"

#define MAX_ROOMS 1000

void write_to_file(const char* path, const struct room* rooms, int count);
struct room* read_from_file(const char* path, int* count);

#endif
