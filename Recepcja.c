#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <time.h>
#include <pthread.h>

#define PORT 8080
#define ERR(s) (perror(s), exit(EXIT_FAILURE))
#define ROOM_SIZES 4


enum room_size{
    REGULAR,
    FAMILY_SIZE,
    APARTAMENT,
    PRESIDENT
};
const char* parse_rozmiar(enum room_size size)
{
    switch(size){
        case REGULAR:     return "zwykly";
        case FAMILY_SIZE: return "rodzinny";
        case APARTAMENT:  return "apartament";
        case PRESIDENT:   return "prezydencki";
    }
    return "nieznany";
}
struct room{
    int room_number;
    int free; // 0-free 1-taken
    enum room_size size;
};

struct klient_args{
    pthread_mutex_t* mutexes;
    int klient_fd;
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

int czytaj_klienta(int fd)
{
    char buffer[1024];
    int n = read(fd,buffer,1024);
    int rozmiar;
    if(n>0){
        rozmiar =  buffer[0]-'0';
    }else{
        return -1;
    }
    if(rozmiar>=0 && rozmiar<ROOM_SIZES)
    {
        return rozmiar;
    }else{
        return -1;
    }
}
void* obsluz_klienta(void* args)
{
    struct klient_args* k = args;
    int rozmiar_pokoju = czytaj_klienta(k->klient_fd);
    int poszukiwany_rozmiar = rozmiar_pokoju;
    int znaleziony_rozmiar;
    if(rozmiar_pokoju==-1){
       dprintf(k->klient_fd,"podales zly rozmiar pokoju dla naszego hotelu :(");
       close(k->klient_fd);
        free(k);
        return NULL;
    }

    int znaleziono = 0;
    int przeszukano=0;
    int id_znalezionego_pokoju;
    while(rozmiar_pokoju < ROOM_SIZES && znaleziono==0)
    {
        for(int i=0;i<k->room_count;i++)
        {
            pthread_mutex_lock(&k->mutexes[i]);
            if(k->rooms[i].size == rozmiar_pokoju){
                if(k->rooms[i].free==0){
                    k->rooms[i].free = 1;
                    //zwroc do klienta numer pokoju i rozmiar 
                    // i wiadomosc 
                    znaleziono = 1;
                    id_znalezionego_pokoju = k->rooms[i].room_number;
                    pthread_mutex_unlock(&k->mutexes[i]);
                     znaleziony_rozmiar = rozmiar_pokoju;
                    break;
                }
            }
            pthread_mutex_unlock(&k->mutexes[i]);
        }
        rozmiar_pokoju++;
        przeszukano++;
    }
    if(znaleziono==0){
        //zwroc wiadomosc ze wszsyrko jest zajete musi poczekac 
       dprintf(k->klient_fd," niestety w naszym hotelu wszystko jest narazie zarezerowane :(");

    }else{
      if(znaleziony_rozmiar == poszukiwany_rozmiar)
      {
       dprintf(k->klient_fd,"Oto klucz do pokoju: %d w rozmiarze %s",id_znalezionego_pokoju,parse_rozmiar(znaleziony_rozmiar));
      }else{
       dprintf(k->klient_fd,"Oto prezent od hotelu, Awansowalismy twoj pokoj: Oto klucz do pokoju: %d w rozmiarze %s",id_znalezionego_pokoju,parse_rozmiar(znaleziony_rozmiar));
      }
    }
    close(k->klient_fd);
    free(k);
    return NULL;
}
int main(void)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) ERR("socket");

    int on = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1)
        ERR("setsockopt");

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    int bd = bind(fd,(struct sockaddr*)&addr,sizeof(addr));
    if(bd == -1) ERR("bind");

    listen(fd,16);
    int room_number = 50;
    struct room* rooms = create_rooms(room_number);
    pthread_mutex_t room_mutexes[room_number];
    for(int i=0;i<room_number;i++)
    {
        pthread_mutex_init(&room_mutexes[i],NULL);
    }

    pthread_t klient_ids[10];
    for(int i=0;i<10;i++)
    {
        int klient = accept(fd,NULL,NULL);
        printf("Nowy klient\n");
        struct klient_args* klient_arg = malloc(sizeof(struct klient_args));
        klient_arg->klient_fd = klient;
        klient_arg->mutexes = room_mutexes;
        klient_arg->room_count = room_number;
        klient_arg->rooms = rooms;
        pthread_create(&klient_ids[i],NULL,obsluz_klienta,klient_arg);
        
    }
    for(int i=0;i<10;i++)
    {
        pthread_join(klient_ids[i],NULL);
    }
    close(fd);
    free_rooms(rooms);
    return 0;
}