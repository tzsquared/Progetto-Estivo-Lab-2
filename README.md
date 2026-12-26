# Emergency dispatcher

A multithreaded C11 program that assigns rescuers (firefighters, police, ambulances) to emergencies on a 2D grid. Summer project for the Laboratory 2 course at the University of Pisa, 2024/25.

A client sends emergencies through a POSIX message queue. The server checks them, picks the rescuers, works out their travel time and writes every step to `progetto_estivo.log`. Priority 1 emergencies expire after 30 seconds, priority 2 after 10.

## Run it

It needs Linux: macOS has no POSIX message queues.

```bash
make
./server
```

In another terminal:

```bash
./client Furto 30 150 0       # name, x, y, delay in seconds
./client -f emergenze.txt     # one emergency per line
./client exit                 # stops the server
```

## Configuration

| File | Contents |
|---|---|
| `env.conf` | Queue name and grid size |
| `rescuers.conf` | Rescuers: type, number, speed, base |
| `emergency_types.conf` | Emergencies: priority and rescuers needed |

## Author

Mattia Mazza
