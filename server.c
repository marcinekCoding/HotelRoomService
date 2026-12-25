#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <poll.h>

#include "room.h"
#include "storage.h"

#define PORT 8080
#define ERR(s) (perror(s), exit(EXIT_FAILURE))
#define POLL_MS 500
#define DATAFILE "recepdata.txt"
#define DEFAULT_ROOM_COUNT 5

struct client_args{
    pthread_mutex_t* mutexes;
    int client_fd;
    int room_count;
    struct room* rooms;
};

static pthread_mutex_t stop_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t clients_done = PTHREAD_COND_INITIALIZER;
static int stop = 0;
static int active_clients = 0;

static int should_stop(void)
{
    pthread_mutex_lock(&stop_mutex);
    int result = stop;
    pthread_mutex_unlock(&stop_mutex);
    return result;
}

static void client_started(void)
{
    pthread_mutex_lock(&stop_mutex);
    active_clients++;
    pthread_mutex_unlock(&stop_mutex);
}

static void client_finished(void)
{
    pthread_mutex_lock(&stop_mutex);
    active_clients--;
    if(active_clients==0) pthread_cond_signal(&clients_done);
    pthread_mutex_unlock(&stop_mutex);
}

static int wait_for_fd(int fd)
{
    struct pollfd p = {.fd = fd, .events = POLLIN};
    while(!should_stop())
    {
        if(poll(&p,1,POLL_MS) > 0) return 1;
    }
    return 0;
}

static void write_options(int fd)
{
    dprintf(fd,"Welcome to our hotel! Please choose a room size:\n");
    for(int i=0;i<ROOM_SIZES;i++)
    {
        dprintf(fd,"%d - %s\n",i,parse_size(i));
    }
    dprintf(fd,"Your choice: ");
}

static int get_pin(void)
{
    return 100 + (int)arc4random_uniform(900);
}

static int read_client(int fd)
{
    char buffer[1024];
    int n = read(fd,buffer,sizeof(buffer));
    if(n <= 0) return -1;

    int size = buffer[0]-'0';
    if(size < 0 || size >= ROOM_SIZES) return -1;
    return size;
}

static void update_file(const char* path, struct room* rooms, int count, pthread_mutex_t* mutexes)
{
    // lock mutexes
    for(int i=0;i<count;i++)
    {
        pthread_mutex_lock(&mutexes[i]);
    }
    // save
    write_to_file(path,rooms,count);
    // unlock mutexes
    for(int i=0;i<count;i++)
    {
        pthread_mutex_unlock(&mutexes[i]);
    }
}
static int release_room (struct client_args* k,int room_number)
{
    if(room_number >= k->room_count || room_number < 0)
    {
        return -1; // nie ma takiego pokoju
    }
    pthread_mutex_lock(&k->mutexes[room_number]);
    if(k->rooms[room_number].taken == 0)
    {
        pthread_mutex_unlock(&k->mutexes[room_number]);
        return 1; // room is already free
    }else{
        k->rooms[room_number].taken = 0;
        k->rooms[room_number].pin = 0;
    }
    pthread_mutex_unlock(&k->mutexes[room_number]);
    return 0; // room is now free
}
static void* handle_client(void* args)
{
    struct client_args* k = args;
    write_options(k->client_fd);
    if(!wait_for_fd(k->client_fd)){
        dprintf(k->client_fd,"\nThe hotel is closing, please come back later\n");
        close(k->client_fd);
        free(k);
        client_finished();
        return NULL;
    }

    int requested_size = read_client(k->client_fd);
    if(requested_size==-1){
        dprintf(k->client_fd,"you provided an invalid room size for our hotel :(\n");
        close(k->client_fd);
        free(k);
        client_finished();
        return NULL;
    }

    int found = 0;
    int found_room_id = -1;
    int found_size = -1;
    int found_pin = 0;
    for(int size=requested_size; size<ROOM_SIZES && !found; size++)
    {
        for(int i=0;i<k->room_count && !found;i++)
        {
            pthread_mutex_lock(&k->mutexes[i]);
            if((int)k->rooms[i].size == size && !k->rooms[i].taken)
            {
                k->rooms[i].taken = 1;
                //return the room number and size to the client
                // and a message
                k->rooms[i].pin = get_pin();
                found = 1;
                found_room_id = k->rooms[i].room_number;
                found_size = size;
                found_pin = k->rooms[i].pin;
            }
            pthread_mutex_unlock(&k->mutexes[i]);
        }
    }

    if(!found){
        //return a message that everything is taken, the client has to wait
        dprintf(k->client_fd,"unfortunately everything in our hotel is currently booked :(\n");
    }else{
        update_file(DATAFILE,k->rooms,k->room_count,k->mutexes);
        if(found_size != requested_size)
        {
            dprintf(k->client_fd,"Here is a gift from the hotel, We upgraded your room: ");
        }
        dprintf(k->client_fd,"Here is the key to room: %d of size %s\n",found_room_id,parse_size(found_size));
        dprintf(k->client_fd,"Your PIN for check-out: %d\n",found_pin);
    }
    close(k->client_fd);
    free(k);
    client_finished();
    return NULL;
}

static void* handle_sigint(void* args)
{
    sigset_t* mask = args;
    int sig;
    sigwait(mask,&sig);

    pthread_mutex_lock(&stop_mutex);
    stop = 1;
    pthread_mutex_unlock(&stop_mutex);
    return NULL;
}

int main(void)
{
    signal(SIGPIPE,SIG_IGN); // ignore when a client disconnects

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask,SIGINT);
    pthread_sigmask(SIG_BLOCK,&mask,NULL);

    pthread_t signal_thread;
    if(pthread_create(&signal_thread,NULL,handle_sigint,&mask) != 0)
    {
        fprintf(stderr,"cannot create the signal thread\n");
        exit(EXIT_FAILURE);
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if(fd == -1) ERR("socket");

    int on = 1;
    if(setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1)
        ERR("setsockopt");

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if(bind(fd,(struct sockaddr*)&addr,sizeof(addr)) == -1) ERR("bind");
    if(listen(fd,16) == -1) ERR("listen");

    int room_count;
    struct room* rooms = read_from_file(DATAFILE,&room_count);
    if(rooms == NULL)
    {
        room_count = DEFAULT_ROOM_COUNT;
        rooms = create_rooms(room_count);
        if(rooms == NULL) ERR("malloc");
    }
    pthread_mutex_t room_mutexes[room_count];
    for(int i=0;i<room_count;i++)
    {
        pthread_mutex_init(&room_mutexes[i],NULL);
    }

    while(wait_for_fd(fd))
    {
        int client = accept(fd,NULL,NULL);
        if(client == -1) continue;
        printf("New client\n");

        struct client_args* client_arg = malloc(sizeof(struct client_args));
        if(client_arg == NULL)
        {
            close(client);
            continue;
        }
        client_arg->client_fd = client;
        client_arg->mutexes = room_mutexes;
        client_arg->room_count = room_count;
        client_arg->rooms = rooms;

        client_started();
        pthread_t client_id;
        if(pthread_create(&client_id,NULL,handle_client,client_arg) != 0)
        {
            close(client);
            free(client_arg);
            client_finished();
            continue;
        }
        pthread_detach(client_id);
    }

    printf("Server is shutting down\n");
    close(fd);
    pthread_join(signal_thread,NULL);

    pthread_mutex_lock(&stop_mutex);
    while(active_clients > 0) pthread_cond_wait(&clients_done,&stop_mutex);
    pthread_mutex_unlock(&stop_mutex);

    for(int i=0;i<room_count;i++)
    {
        pthread_mutex_destroy(&room_mutexes[i]);
    }
    write_to_file(DATAFILE,rooms,room_count);
    free_rooms(rooms);
    return 0;
}
