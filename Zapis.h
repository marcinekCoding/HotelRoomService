#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>

#define MAX_ROOMS 1000

enum room_size{
    REGULAR,
    FAMILY_SIZE,
    APARTMENT,
    PRESIDENT
};

struct room{
    int room_number;
    int free; // 0-free 1-taken
    enum room_size size;
};

void write_to_file(char* path,struct room* rooms,int count)
{
    printf("zapisuje do pliku...\n");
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
        int number = rooms[i].room_number;
        int taken = rooms[i].free;
        int size = rooms[i].size;
        fprintf(file,"%d %d %d\n",number,taken,size);
    }
    // the old file is replaced only when the new one is complete
    int failed = ferror(file) || fflush(file) != 0 || fsync(fileno(file)) == -1;
    if(fclose(file) != 0) failed = 1;
    if(failed || rename(tmp_path,path) == -1)
    {
        perror("write_to_file");
        remove(tmp_path);
        return;
    }
    printf("zapisano\n");
}
void bad_file(char* path)
{
    fprintf(stderr,"%s: wrong file format\n",path);
    exit(EXIT_FAILURE);
}
// returns NULL if the file does not exist yet
struct room* read_from_file(char* path,int* c)
{
    printf("odczyt z pliku...\n");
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
    if(sscanf(line,"%d",&room_count) != 1) bad_file(path); // liczba pokoi
    if(room_count < 1 || room_count > MAX_ROOMS) bad_file(path);

    struct room* rooms = malloc(room_count * sizeof(struct room));
    if(rooms == NULL)
    {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    int i = 0;
    *c = room_count;

    while(i < room_count && fgets(line, sizeof(line), file) != NULL)
    {
        int number, taken, size;
        if(sscanf(line,"%d %d %d",&number,&taken,&size) != 3) bad_file(path);
        if(taken < 0 || taken > 1 || size < REGULAR || size > PRESIDENT) bad_file(path);
        rooms[i].room_number = number;
        rooms[i].free = taken;
        rooms[i].size = size;
        i++;
    }
    fclose(file);
    if(i != room_count) bad_file(path);
    return rooms;
}