#include "room.h"

#include <stdlib.h>
#include <time.h>

const char* parse_size(enum room_size size)
{
    switch(size){
        case REGULAR:     return "regular";
        case FAMILY_SIZE: return "family";
        case APARTMENT:   return "apartment";
        case PRESIDENT:   return "presidential";
    }
    return "unknown";
}

struct room* create_rooms(int n)
{
    srand(time(NULL));
    struct room* rooms = malloc(n * sizeof(struct room));
    if(rooms == NULL) return NULL;
    for(int i=0;i<n;i++)
    {
        rooms[i].room_number = i;
        rooms[i].taken = 0;
        rooms[i].size = rand()%ROOM_SIZES;
        rooms[i].pin = 0;
    }
    return rooms;
}

void free_rooms(struct room* rooms)
{
    free(rooms);
}
