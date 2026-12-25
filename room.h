#ifndef ROOM_H
#define ROOM_H

#define ROOM_SIZES 4

enum room_size{
    REGULAR,
    FAMILY_SIZE,
    APARTMENT,
    PRESIDENT
};

struct room{
    int room_number;
    int taken; // 0-free 1-taken
    enum room_size size;
    int pin; //0-room free
};

const char* parse_size(enum room_size size);

struct room* create_rooms(int n);
void free_rooms(struct room* rooms);

#endif
