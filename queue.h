#ifndef QUEUE_H
#define QUEUE_H

#include "types.h"

#ifdef __APPLE__
#include <sys/socket.h>
#include <sys/un.h>
typedef int message_queue_t;
#else
typedef mqd_t message_queue_t;
#endif

int queue_server_open(message_queue_t *queue, const char *name);
int queue_client_open(message_queue_t *queue, const char *name);
ssize_t queue_send(message_queue_t queue, const char *name, const char *message, size_t size);
ssize_t queue_receive(message_queue_t queue, char *buffer, size_t size);
int queue_close(message_queue_t queue);
int queue_unlink(const char *name);

#endif
