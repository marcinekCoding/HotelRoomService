#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <time.h>
#include <pthread.h>
#include <signal.h>

#define PORT 8080
#define ERR(s) (perror(s), exit(EXIT_FAILURE))
#define ROOM_SIZES 4


enum room_size{
    REGULAR,
    FAMILY_SIZE,
    APARTMENT,
    PRESIDENT
};
const char* parse_size(enum room_size size)
{
    switch(size){
        case REGULAR:     return "regular";
        case FAMILY_SIZE: return "family";
        case APARTMENT:  return "apartment";
        case PRESIDENT:   return "presidential";
    }
    return "unknown";
}
struct room{
    int room_number;
    int free; // 0-free 1-taken
    enum room_size size;
};

struct client_args{
    pthread_mutex_t* mutexes;
    int client_fd;
    int room_count;
    struct room* rooms;
};

struct room* create_rooms(int n)
{
    srand(time(NULL));
    struct room* rooms = malloc(n*sizeof(struct room));
    for(int i=0;i<n;i++)
    {
        int size = rand()%ROOM_SIZES;
        rooms[i].free = 0;
        rooms[i].room_number = i;
        rooms[i].size = size;
    }
    return rooms;
}
void free_rooms(struct room* rooms)
{
    free(rooms);
}

void write_options(int fd)
{
    dprintf(fd,"Welcome to our hotel! Please choose a room size:\n");
    for(int i=0;i<ROOM_SIZES;i++)
    {
        dprintf(fd,"%d - %s\n",i,parse_size(i));
    }
    dprintf(fd,"Your choice: ");
}

int read_client(int fd)
{
    char buffer[1024];
    int n = read(fd,buffer,1024);
    int size;
    if(n>0){
        size =  buffer[0]-'0';
    }else{
        return -1;
    }
    if(size>=0 && size<ROOM_SIZES)
    {
        return size;
    }else{
        return -1;
    }
}
void* handle_client(void* args)
{
    struct client_args* k = args;
    write_options(k->client_fd);
    int room_size = read_client(k->client_fd);
    int requested_size = room_size;
    int found_size;
    if(room_size==-1){
       dprintf(k->client_fd,"you provided an invalid room size for our hotel :(\n");
       close(k->client_fd);
        free(k);
        return NULL;
    }

    int found = 0;
    int searched=0;
    int found_room_id;
    while(room_size < ROOM_SIZES && found==0)
    {
        for(int i=0;i<k->room_count;i++)
        {
            pthread_mutex_lock(&k->mutexes[i]);
            if(k->rooms[i].size == room_size){
                if(k->rooms[i].free==0){
                    k->rooms[i].free = 1;
                    //return the room number and size to the client 
                    // and a message 
                    found = 1;
                    found_room_id = k->rooms[i].room_number;
                    pthread_mutex_unlock(&k->mutexes[i]);
                     found_size = room_size;
                    break;
                }
            }
            pthread_mutex_unlock(&k->mutexes[i]);
        }
        room_size++;
        searched++;
    }
    if(found==0){
        //return a message that everything is taken, the client has to wait 
       dprintf(k->client_fd," unfortunately everything in our hotel is currently booked :(\n");

    }else{
      if(found_size == requested_size)
      {
       dprintf(k->client_fd,"Here is the key to room: %d of size %s\n",found_room_id,parse_size(found_size));
      }else{
       dprintf(k->client_fd,"Here is a gift from the hotel, We upgraded your room: Here is the key to room: %d of size %s\n",found_room_id,parse_size(found_size));
      }
    }
    close(k->client_fd);
    free(k);
    return NULL;
}
int main(void)
{
    signal(SIGPIPE,SIG_IGN); // ignoruje jak klient sie rozlaczy
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) ERR("socket");

    int on = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1)
        ERR("setsockopt");

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    int bd = bind(fd,(struct sockaddr*)&addr,sizeof(addr));
    if(bd == -1) ERR("bind");

    listen(fd,16);
    int room_number = 5;
    struct room* rooms = create_rooms(room_number);
    pthread_mutex_t room_mutexes[room_number];
    for(int i=0;i<room_number;i++)
    {
        pthread_mutex_init(&room_mutexes[i],NULL);
    }

    while(1)
    {
        int client = accept(fd,NULL,NULL);
        printf("New client\n");
        pthread_t client_id;
        struct client_args* client_arg = malloc(sizeof(struct client_args));
        client_arg->client_fd = client;
        client_arg->mutexes = room_mutexes;
        client_arg->room_count = room_number;
        client_arg->rooms = rooms;
        pthread_create(&client_id,NULL,handle_client,client_arg);
        pthread_detach(client_id);
        
    }
}