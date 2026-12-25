#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void write_to_file(const char* path, const struct room* rooms, int count)
{
    char tmp_path[256];
    int n = snprintf(tmp_path,sizeof(tmp_path),"%s.tmp",path);
    if(n < 0 || n >= (int)sizeof(tmp_path))
    {
        fprintf(stderr,"path is too long\n");
        return;
    }
    FILE* file = fopen(tmp_path,"w");
    if(file == NULL)
    {
        perror("fopen");
        return;
    }
    fprintf(file,"%d\n",count);
    for(int i=0;i<count;i++)
    {
        fprintf(file,"%d %d %d %d\n",rooms[i].room_number,rooms[i].taken,(int)rooms[i].size,rooms[i].pin);
    }

    int failed = ferror(file) || fflush(file) != 0 || fsync(fileno(file)) == -1;
    if(fclose(file) != 0) failed = 1;
    if(failed || rename(tmp_path,path) == -1)
    {
        perror("write_to_file");
        remove(tmp_path);
        return;
    }
    printf("Rooms saved to %s\n",path);
}

static void bad_file(const char* path)
{
    fprintf(stderr,"%s: wrong file format\n",path);
    exit(EXIT_FAILURE);
}

struct room* read_from_file(const char* path, int* count)
{
    FILE* file = fopen(path,"r");
    if(file == NULL)
    {
        if(errno == ENOENT) return NULL;
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    char line[128];
    int room_count;
    if(fgets(line,sizeof(line),file) == NULL) bad_file(path);
    if(sscanf(line,"%d",&room_count) != 1) bad_file(path); // number of rooms
    if(room_count < 1 || room_count > MAX_ROOMS) bad_file(path);

    struct room* rooms = malloc(room_count * sizeof(struct room));
    if(rooms == NULL)
    {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    int i = 0;
    while(i < room_count && fgets(line,sizeof(line),file) != NULL)
    {
        int number, taken, size, pin;
        if(sscanf(line,"%d %d %d %d",&number,&taken,&size,&pin) != 4) bad_file(path);
        if(taken < 0 || taken > 1 || size < 0 || size >= ROOM_SIZES) bad_file(path);
        if(pin < 0 || (taken && pin == 0) || (!taken && pin != 0)) bad_file(path);
        rooms[i].room_number = number;
        rooms[i].taken = taken;
        rooms[i].size = size;
        rooms[i].pin = pin;
        i++;
    }
    fclose(file);
    if(i != room_count) bad_file(path);

    *count = room_count;
    printf("Rooms loaded from %s\n",path);
    return rooms;
}
