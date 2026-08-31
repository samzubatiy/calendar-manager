#include "event.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Copy text into a fixed size field, cutting it short if it does not fit. */
static void copy_field(char *dest, size_t size, const char *text)
{
    if (text == NULL) {
        dest[0] = '\0';
        return;
    }
    strncpy(dest, text, size - 1);
    dest[size - 1] = '\0';
}

static void to_lower(char *text)
{
    for (; *text != '\0'; text++) {
        *text = (char)tolower((unsigned char)*text);
    }
}

/* Compare two strings ignoring case. Returns 0 if they match. */
static int compare_no_case(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);

        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return *a - *b;
}

Event *event_create(const char *title, const char *location,
                    DateTime start, DateTime end)
{
    if (title == NULL || title[0] == '\0') {
        return NULL;
    }
    if (!dt_is_valid(start) || !dt_is_valid(end)) {
        return NULL;
    }
    if (dt_compare(start, end) >= 0) {
        return NULL;
    }

    Event *event = calloc(1, sizeof(Event));
    if (event == NULL) {
        return NULL;
    }

    copy_field(event->title, sizeof(event->title), title);
    copy_field(event->location, sizeof(event->location), location);
    event->start = start;
    event->end = end;
    return event;
}

void event_destroy(Event *event)
{
    free(event);
}

long event_duration(const Event *event)
{
    return dt_to_minutes(event->end) - dt_to_minutes(event->start);
}

bool event_set_title(Event *event, const char *title)
{
    if (event == NULL || title == NULL || title[0] == '\0') {
        return false;
    }
    copy_field(event->title, sizeof(event->title), title);
    return true;
}

void event_set_location(Event *event, const char *location)
{
    if (event != NULL) {
        copy_field(event->location, sizeof(event->location), location);
    }
}

bool event_add_tag(Event *event, const char *tag)
{
    if (event == NULL || tag == NULL || tag[0] == '\0') {
        return false;
    }
    if (event->tag_count >= EVENT_TAGS_MAX) {
        return false;
    }
    if (event_has_tag(event, tag)) {
        return false;
    }

    copy_field(event->tags[event->tag_count], EVENT_TAG_MAX, tag);
    to_lower(event->tags[event->tag_count]);
    event->tag_count++;
    return true;
}

bool event_remove_tag(Event *event, const char *tag)
{
    if (event == NULL || tag == NULL) {
        return false;
    }

    for (int i = 0; i < event->tag_count; i++) {
        if (compare_no_case(event->tags[i], tag) != 0) {
            continue;
        }

        /* Move the last tag into the gap. The order of tags does not matter. */
        event->tag_count--;
        if (i != event->tag_count) {
            copy_field(event->tags[i], EVENT_TAG_MAX,
                       event->tags[event->tag_count]);
        }
        return true;
    }
    return false;
}

bool event_has_tag(const Event *event, const char *tag)
{
    if (event == NULL || tag == NULL) {
        return false;
    }

    for (int i = 0; i < event->tag_count; i++) {
        if (compare_no_case(event->tags[i], tag) == 0) {
            return true;
        }
    }
    return false;
}

bool event_overlaps(const Event *a, const Event *b)
{
    return dt_compare(a->start, b->end) < 0 && dt_compare(b->start, a->end) < 0;
}
