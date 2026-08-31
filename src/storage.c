#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILE_HEADER "# calendar v1"
#define LINE_MAX_LEN 512

/* Remove the newline that fgets leaves on the end of a line. */
static void trim_newline(char *line)
{
    size_t length = strlen(line);

    while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
        length--;
        line[length] = '\0';
    }
}

bool storage_save(const Calendar *cal, const char *path,
                  char *err, size_t errlen)
{
    char unused[STORAGE_ERROR_MAX];

    if (err == NULL) {
        err = unused;
        errlen = sizeof(unused);
    }
    if (cal == NULL || path == NULL) {
        snprintf(err, errlen, "save: no calendar or no file name");
        return false;
    }

    FILE *file = fopen(path, "w");
    if (file == NULL) {
        snprintf(err, errlen, "save: cannot open %s: %s", path, strerror(errno));
        return false;
    }

    fprintf(file, "%s\n", FILE_HEADER);

    char start_text[DT_STRING_LEN];
    char end_text[DT_STRING_LEN];

    for (const Event *event = cal->head; event != NULL; event = event->next) {
        fprintf(file, "EVENT\n");
        fprintf(file, "id=%d\n", event->id);
        fprintf(file, "title=%s\n", event->title);

        if (event->location[0] != '\0') {
            fprintf(file, "location=%s\n", event->location);
        }

        fprintf(file, "start=%s\n",
                dt_format(event->start, start_text, sizeof(start_text)));
        fprintf(file, "end=%s\n",
                dt_format(event->end, end_text, sizeof(end_text)));

        if (event->tag_count > 0) {
            fprintf(file, "tags=%s", event->tags[0]);
            for (int i = 1; i < event->tag_count; i++) {
                fprintf(file, ",%s", event->tags[i]);
            }
            fprintf(file, "\n");
        }

        fprintf(file, "END\n");
    }

    bool write_failed = ferror(file) != 0;
    if (fclose(file) != 0 || write_failed) {
        snprintf(err, errlen, "save: could not write %s", path);
        return false;
    }
    return true;
}

/*
 * Read a whole number. Returns false if the text is not one.
 * atoi would turn "abc" into 0 without saying anything was wrong.
 */
static bool read_number(const char *text, int *out)
{
    char *stop = NULL;
    long value = strtol(text, &stop, 10);

    if (stop == text || *stop != '\0' || value < 0 || value > 1000000) {
        return false;
    }
    *out = (int)value;
    return true;
}

/*
 * Split a comma separated list of tags and put them on the event.
 * Tags past the limit, and repeated tags, are dropped on purpose.
 */
static void add_tags(Event *event, char *text)
{
    char *tag = strtok(text, ",");

    while (tag != NULL) {
        while (*tag == ' ') {
            tag++;
        }
        event_add_tag(event, tag);
        tag = strtok(NULL, ",");
    }
}

Calendar *storage_load(const char *path, char *err, size_t errlen)
{
    char unused[STORAGE_ERROR_MAX];

    if (err == NULL) {
        err = unused;
        errlen = sizeof(unused);
    }
    if (path == NULL) {
        snprintf(err, errlen, "load: no file name");
        return NULL;
    }

    FILE *file = fopen(path, "r");
    if (file == NULL) {
        snprintf(err, errlen, "load: cannot open %s: %s", path, strerror(errno));
        return NULL;
    }

    Calendar *cal = calendar_create();
    if (cal == NULL) {
        fclose(file);
        snprintf(err, errlen, "load: out of memory");
        return NULL;
    }

    /* Fields of the event block we are reading right now. */
    bool in_block = false;
    int id = 0;
    char title[EVENT_TITLE_MAX];
    char location[EVENT_LOCATION_MAX];
    char tags[LINE_MAX_LEN];
    DateTime start;
    DateTime end;
    bool have_start = false;
    bool have_end = false;

    char line[LINE_MAX_LEN];
    int line_number = 0;
    bool ok = true;

    while (ok && fgets(line, sizeof(line), file) != NULL) {
        line_number++;
        trim_newline(line);

        /* Skip blank lines and comments. */
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        if (strcmp(line, "EVENT") == 0) {
            in_block = true;
            id = 0;
            title[0] = '\0';
            location[0] = '\0';
            tags[0] = '\0';
            have_start = false;
            have_end = false;
            continue;
        }

        if (strcmp(line, "END") == 0) {
            if (!in_block) {
                snprintf(err, errlen, "load: line %d: END without EVENT",
                         line_number);
                ok = false;
                break;
            }
            if (title[0] == '\0' || !have_start || !have_end) {
                snprintf(err, errlen,
                         "load: line %d: event needs a title, a start and an end",
                         line_number);
                ok = false;
                break;
            }

            Event *event = event_create(title, location, start, end);
            if (event == NULL) {
                snprintf(err, errlen,
                         "load: line %d: the end must come after the start",
                         line_number);
                ok = false;
                break;
            }

            event->id = id;
            if (tags[0] != '\0') {
                add_tags(event, tags);
            }

            if (calendar_add(cal, event) < 0) {
                snprintf(err, errlen, "load: line %d: two events have id %d",
                         line_number, id);
                event_destroy(event);
                ok = false;
                break;
            }

            in_block = false;
            continue;
        }

        if (!in_block) {
            snprintf(err, errlen, "load: line %d: this line is outside an event",
                     line_number);
            ok = false;
            break;
        }

        /* Every other line inside a block looks like key=value. */
        char *equals = strchr(line, '=');
        if (equals == NULL) {
            snprintf(err, errlen, "load: line %d: expected key=value",
                     line_number);
            ok = false;
            break;
        }
        *equals = '\0';

        const char *key = line;
        const char *value = equals + 1;

        if (strcmp(key, "id") == 0) {
            if (!read_number(value, &id)) {
                snprintf(err, errlen, "load: line %d: bad id", line_number);
                ok = false;
                break;
            }
        } else if (strcmp(key, "title") == 0) {
            snprintf(title, sizeof(title), "%s", value);
        } else if (strcmp(key, "location") == 0) {
            snprintf(location, sizeof(location), "%s", value);
        } else if (strcmp(key, "tags") == 0) {
            snprintf(tags, sizeof(tags), "%s", value);
        } else if (strcmp(key, "start") == 0) {
            if (!dt_parse(value, &start)) {
                snprintf(err, errlen, "load: line %d: bad start time",
                         line_number);
                ok = false;
                break;
            }
            have_start = true;
        } else if (strcmp(key, "end") == 0) {
            if (!dt_parse(value, &end)) {
                snprintf(err, errlen, "load: line %d: bad end time", line_number);
                ok = false;
                break;
            }
            have_end = true;
        }
        /* Any other key is ignored. */
    }

    if (ok && in_block) {
        snprintf(err, errlen, "load: the last event has no END line");
        ok = false;
    }

    fclose(file);

    if (!ok) {
        calendar_destroy(cal);
        return NULL;
    }
    return cal;
}
