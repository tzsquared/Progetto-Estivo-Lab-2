#ifndef TYPES
#define TYPES

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#ifndef __APPLE__
#include <mqueue.h>
#endif
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#ifdef __APPLE__
#include "threads_compat.h"
#else
#include <threads.h>
#endif
#include <time.h>
#include <unistd.h>

#define EMERGENCY_NAME_LENGTH 64
#define MAX_MSG_Q 10
#define MAX_SIZE 1024
#define MAX_EMERGENZE 100
#define DIMENSIONE_CODA_THREAD MAX_EMERGENZE
#define PRIORITY_1 30
#define PRIORITY_2 10
#define LOG_FILE "progetto_estivo.log"
#define MAX_LOG_MSG 1024

typedef enum { IDLE, EN_ROUTE_TO_SCENE, ON_SCENE, RETURNING_TO_BASE } rescuers_status_t;
typedef enum { WAITING, ASSIGNED, IN_PROGRESS, PAUSED, COMPLETED, CANCELLED, TIMEOUT } emergency_status_t;

typedef struct {
    char *rescuer_type_name;
    int speed;
    int x;
    int y;
} rescuer_type_t;

typedef struct {
    int id;
    int x;
    int y;
    rescuer_type_t *rescuer;
    rescuers_status_t status;
} rescuer_digital_twin_t;

typedef struct {
    rescuer_type_t *type;
    int required_count;
    int time_to_manage;
} rescuer_request_t;

typedef struct {
    short priority;
    char *emergency_desc;
    rescuer_request_t *rescuers;
    int rescuers_req_number;
} emergency_type_t;

typedef struct {
    char emergency_name[EMERGENCY_NAME_LENGTH];
    int x;
    int y;
    time_t timestamp;
} emergency_request_t;

typedef struct {
    emergency_type_t type;
    emergency_status_t status;
    int x;
    int y;
    time_t time;
    int rescuer_count;
    rescuer_digital_twin_t *rescuers_dt;
} emergency_t;

typedef struct {
    thrd_t thread;
    bool occupato;
    int emer_id;
    bool terminato;
} thread_slot_t;

#endif
