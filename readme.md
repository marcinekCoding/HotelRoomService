# Hotel: a multithreaded TCP server in C

A room booking server written in C with POSIX sockets and no external libraries. A client connects over the network, picks a room size and gets the number of a free room. Many clients can book at the same time, and no room is ever given to two people.

It runs on my own server: an old computer on which I installed Debian.

## How it works

```
client ──TCP──> accept() ──> separate thread ──> room search ──> reply
                                                     │
                                            one mutex per room
```

- Every client has its own thread, so one slow client does not block the others.
- Every room has its own mutex, so different rooms can be booked at the same time.
- If no room of the chosen size is free, the client gets a bigger one.
- Every booking gets a random 3-digit PIN, which will be needed to check out.
- Ctrl+C shuts the server down: waiting clients get a message and all resources are released.
- Bookings are saved to `recepdata.txt` and restored when the server restarts.

## Getting started

```
make
./server
```

In another terminal:

```
nc 127.0.0.1 8080
```

The server greets the guest and lists the room sizes. Type a number and press Enter:

```
Welcome to our hotel! Please choose a room size:
0 - regular
1 - family
2 - apartment
3 - presidential
Your choice: 2
Here is the key to room: 3 of size apartment
Your PIN for check-out: 482
```

`make asan` and `make tsan` build versions that detect memory errors and data races between threads.

## Code structure

| File | Contents |
|---|---|
| `server.c` | network, threads, signals |
| `room.c` | rooms |
| `storage.c` | saving and loading the bookings file |

## Bookings file

The first line is the number of rooms. Every other line describes one room: number, taken (`0` or `1`), size, PIN (`0` if the room is free).

```
3
0 0 2 0
1 1 0 482
2 0 3 0
```

If the file does not exist, the server creates 5 rooms of random sizes. The file is saved in the directory the server was started from. To free all rooms, stop the server and delete the file.

## Problems I solved

**Two people in one room.** Checking that a room is free and taking it happen under the same mutex. If they were separate, two threads could take the same room.

**Threads overwriting each other's data.** Thread arguments kept on the stack of the main loop would be overwritten by the next client. Each client therefore has its own structure on the heap, freed by its thread.

**A slow client blocking a room.** The reply is sent only after the mutex is released.

**Shutting down during a booking.** A separate thread receives SIGINT with `sigwait` and sets a `stop` flag. The main loop uses `poll` with a timeout, so it never gets stuck in `accept`. The rooms are freed only when the number of active clients drops to zero.

**Bookings lost after a crash.** The file is saved after every booking, before the client gets the key. The data first goes to a temporary file, which then replaces the old one with `rename`, so an interrupted save does not destroy the previous data.

**Deadlock while saving.** Saving locks the mutexes of all rooms, always in the same order. The thread releases the mutex of its own room first, because otherwise it would wait for itself.

**A server that would not start without a keyboard.** After I unplugged the monitor and keyboard, the server disappeared from the network. The network was not the cause: the BIOS stopped the boot and waited for the F1 key.

## Hardware

- Debian 13 on an Intel Core i7-2600K with 16 GB of RAM
- remote access over SSH with an Ed25519 key

## Limitations

- A taken room cannot be released through the server yet.
- The connection is not encrypted, so the server is used only on a local network.
- PINs are stored in the bookings file as plain text.

## Roadmap

- [x] no limit on the number of clients
- [x] running as a systemd service
- [x] saving bookings to a file
- [ ] check-out with a PIN
- [ ] HTTP support for booking from a browser
