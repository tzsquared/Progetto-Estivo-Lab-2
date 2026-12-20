#include "queue.h"

#ifdef __APPLE__
#include <sys/socket.h>
#include <sys/un.h>

static int socket_path(struct sockaddr_un *address, const char *name)
{
    memset(address, 0, sizeof(*address));
    address->sun_family = AF_UNIX;
    if (snprintf(address->sun_path, sizeof(address->sun_path), "/tmp/%s.sock", name) >= (int)sizeof(address->sun_path))
    {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

int queue_server_open(message_queue_t *queue, const char *name)
{
    struct sockaddr_un address;
    if (socket_path(&address, name) == -1)
        return -1;
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd == -1)
        return -1;
    unlink(address.sun_path);
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) == -1)
    {
        int error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    *queue = fd;
    return 0;
}

int queue_client_open(message_queue_t *queue, const char *name)
{
    struct sockaddr_un address;
    if (socket_path(&address, name) == -1)
        return -1;
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd == -1)
        return -1;
    *queue = fd;
    return 0;
}

ssize_t queue_send(message_queue_t queue, const char *name, const char *message, size_t size)
{
    struct sockaddr_un address;
    if (socket_path(&address, name) == -1)
        return -1;
    return sendto(queue, message, size, 0, (struct sockaddr *)&address, sizeof(address));
}

ssize_t queue_receive(message_queue_t queue, char *buffer, size_t size)
{
    return recv(queue, buffer, size, 0);
}

int queue_close(message_queue_t queue)
{
    return close(queue);
}

int queue_unlink(const char *name)
{
    struct sockaddr_un address;
    if (socket_path(&address, name) == -1)
        return -1;
    return unlink(address.sun_path);
}
#else
int queue_server_open(message_queue_t *queue, const char *name)
{
    struct mq_attr attr = {0};
    attr.mq_maxmsg = MAX_MSG_Q;
    attr.mq_msgsize = MAX_SIZE;
    *queue = mq_open(name, O_CREAT | O_RDONLY, 0644, &attr);
    return *queue == (mqd_t)-1 ? -1 : 0;
}

int queue_client_open(message_queue_t *queue, const char *name)
{
    *queue = mq_open(name, O_WRONLY);
    return *queue == (mqd_t)-1 ? -1 : 0;
}

ssize_t queue_send(message_queue_t queue, const char *name, const char *message, size_t size)
{
    (void)name;
    if (mq_send(queue, message, size, 0) == -1)
        return -1;
    return (ssize_t)size;
}

ssize_t queue_receive(message_queue_t queue, char *buffer, size_t size)
{
    return mq_receive(queue, buffer, size, NULL);
}

int queue_close(message_queue_t queue)
{
    return mq_close(queue);
}

int queue_unlink(const char *name)
{
    return mq_unlink(name);
}
#endif
