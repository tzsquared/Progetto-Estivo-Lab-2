#define _POSIX_C_SOURCE 200809L
#include "types.h"
#include "env.h"
#include "log.h"
#include <ctype.h>

#define FILENAME "env.conf"

char n_queue[265];
int height;
int width;

static char *trim(char *text)
{
    while (isspace((unsigned char)*text))
        text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return text;
}

int parse_env(int log_enabled)
{
    FILE *file = fopen(FILENAME, "r");
    if (!file)
    {
        perror(FILENAME);
        return -1;
    }
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    bool got_queue = false, got_height = false, got_width = false;
    int result = 0;
    while ((length = getline(&line, &capacity, file)) != -1)
    {
        (void)length;
        char *entry = trim(line);
        if (*entry == '\0' || *entry == '#')
            continue;
        char *equal = strchr(entry, '=');
        if (!equal)
        {
            fprintf(stderr, "%s: riga di configurazione non valida\n", FILENAME);
            result = -1;
            break;
        }
        *equal++ = '\0';
        char *key = trim(entry), *value = trim(equal);
        char *end;
        errno = 0;
        long parsed = strtol(value, &end, 10);
        while (isspace((unsigned char)*end))
            end++;
        if (strcmp(key, "queue") == 0)
        {
            if (!*value || strlen(value) > sizeof(n_queue) - 2 || strchr(value, '/'))
            {
                fprintf(stderr, "%s: nome queue non valido\n", FILENAME);
                result = -1;
                break;
            }
            snprintf(n_queue, sizeof(n_queue), "/%s", value);
            got_queue = true;
        }
        else if (strcmp(key, "height") == 0 || strcmp(key, "width") == 0)
        {
            if (errno || end == value || *end || parsed <= 0 || parsed > INT_MAX)
            {
                fprintf(stderr, "%s: dimensione griglia non valida\n", FILENAME);
                result = -1;
                break;
            }
            if (strcmp(key, "height") == 0)
            {
                height = (int)parsed;
                got_height = true;
            }
            else
            {
                width = (int)parsed;
                got_width = true;
            }
        }
    }
    if (ferror(file))
    {
        perror("Lettura env.conf");
        result = -1;
    }
    if (!got_queue || !got_height || !got_width)
    {
        fprintf(stderr, "%s: servono queue, height e width\n", FILENAME);
        result = -1;
    }
    free(line);
    if (fclose(file) == EOF)
    {
        perror("Chiusura env.conf");
        result = -1;
    }
    if (result == 0 && log_enabled)
    {
        char message[256];
        snprintf(message, sizeof(message), "Coda: %s | Griglia: %dx%d", n_queue, width, height);
        scrivi_log("PARSE_ENV", "FILE_PARSING", message);
    }
    return result;
}
