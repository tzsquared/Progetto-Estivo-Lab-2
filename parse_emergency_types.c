#define _POSIX_C_SOURCE 200809L
#include "types.h"
#include "rescuers.h"
#include "emergency.h"
#include "log.h"
#include <ctype.h>

#define FILENAME "emergency_types.conf"

emergency_type_t *emergenze_totali = NULL;
int tot_emergenze = 0;

static char *trim(char *text)
{
    while (isspace((unsigned char)*text))
        text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return text;
}

static int find_rescuer(const char *name)
{
    for (int i = 0; i < tot_mezzi; i++)
        if (strcmp(name, mezzi_totali[i].rescuer->rescuer_type_name) == 0)
            return i;
    return -1;
}

static int parse_nonnegative(const char *text, int *value)
{
    char *end;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    while (isspace((unsigned char)*end))
        end++;
    if (errno || end == text || *end || parsed < 0 || parsed > INT_MAX)
        return -1;
    *value = (int)parsed;
    return 0;
}

int parse_emergency_types(void)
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
    int result = 0;
    while ((length = getline(&line, &capacity, file)) != -1)
    {
        (void)length;
        char name[128], priority_text[32], extra;
        char *entry = trim(line);
        if (!*entry)
            continue;
        if (sscanf(entry, " [ %127[^]] ] [ %31[^]] ] %c", name, priority_text, &extra) < 2)
        {
            fprintf(stderr, "%s: riga non valida: %s", FILENAME, entry);
            result = -1;
            break;
        }
        trim(name);
        int priority;
        if (!*name || parse_nonnegative(priority_text, &priority) || priority > 2)
        {
            fprintf(stderr, "%s: nome o priorità non validi\n", FILENAME);
            result = -1;
            break;
        }
        char *requirements = strchr(entry, ']');
        requirements = requirements ? strchr(requirements + 1, ']') : NULL;
        if (!requirements)
        {
            result = -1;
            break;
        }
        requirements = trim(requirements + 1);
        emergency_type_t emergency = {.priority = (short)priority};
        emergency.emergency_desc = strdup(name);
        if (!emergency.emergency_desc)
        {
            result = -1;
            break;
        }
        char *save = NULL;
        for (char *part = strtok_r(requirements, ";", &save); part; part = strtok_r(NULL, ";", &save))
        {
            char type_name[128], count_text[32], duration_text[32], trailing;
            if (sscanf(trim(part), " %127[^:]:%31[^,],%31s %c", type_name, count_text, duration_text, &trailing) < 3)
            {
                fprintf(stderr, "%s: requisito soccorritori non valido\n", FILENAME);
                result = -1;
                break;
            }
            trim(type_name);
            trim(count_text);
            trim(duration_text);
            int count, duration;
            if (parse_nonnegative(count_text, &count) || parse_nonnegative(duration_text, &duration) || count < 1 ||
                find_rescuer(type_name) == -1)
            {
                fprintf(stderr, "%s: soccorritore o quantità non validi: %s\n", FILENAME, type_name);
                result = -1;
                break;
            }
            rescuer_request_t *expanded = realloc(emergency.rescuers, (size_t)(emergency.rescuers_req_number + 1) * sizeof(*expanded));
            if (!expanded)
            {
                result = -1;
                break;
            }
            emergency.rescuers = expanded;
            emergency.rescuers[emergency.rescuers_req_number++] = (rescuer_request_t){
                .type = mezzi_totali[find_rescuer(type_name)].rescuer,
                .required_count = count,
                .time_to_manage = duration};
        }
        if (result != 0 || emergency.rescuers_req_number == 0)
        {
            free(emergency.emergency_desc);
            free(emergency.rescuers);
            if (result == 0)
            {
                fprintf(stderr, "%s: emergenza senza requisiti\n", FILENAME);
                result = -1;
            }
            break;
        }
        for (int r = 0; r < emergency.rescuers_req_number; r++)
        {
            int available = 0, required = 0;
            for (int i = 0; i < tot_mezzi; i++)
                if (mezzi_totali[i].rescuer == emergency.rescuers[r].type)
                    available++;
            for (int q = 0; q < emergency.rescuers_req_number; q++)
                if (emergency.rescuers[q].type == emergency.rescuers[r].type)
                    required += emergency.rescuers[q].required_count;
            if (required > available)
            {
                fprintf(stderr, "%s: %s richiede più risorse di quelle configurate\n", FILENAME, name);
                free(emergency.emergency_desc);
                free(emergency.rescuers);
                result = -1;
                break;
            }
        }
        if (result != 0)
            break;
        emergency_type_t *expanded = realloc(emergenze_totali, (size_t)(tot_emergenze + 1) * sizeof(*expanded));
        if (!expanded)
        {
            free(emergency.emergency_desc);
            free(emergency.rescuers);
            result = -1;
            break;
        }
        emergenze_totali = expanded;
        emergenze_totali[tot_emergenze++] = emergency;
    }
    if (ferror(file))
    {
        perror("Lettura emergency_types.conf");
        result = -1;
    }
    free(line);
    if (fclose(file) == EOF)
    {
        perror("Chiusura emergency_types.conf");
        result = -1;
    }
    return result;
}

void free_emergenze(void)
{
    for (int i = 0; i < tot_emergenze; i++)
    {
        free(emergenze_totali[i].emergency_desc);
        free(emergenze_totali[i].rescuers);
    }
    free(emergenze_totali);
    emergenze_totali = NULL;
    tot_emergenze = 0;
}
