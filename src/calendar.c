#include "calendar.h"

#include <ctype.h>
#include <stdlib.h>

Calendar *calendar_create(void)
{
    Calendar *cal = calloc(1, sizeof(Calendar));

    if (cal != NULL) {
        cal->next_id = 1;
    }
    return cal;
}

void calendar_clear(Calendar *cal)
{
    if (cal == NULL) {
        return;
    }

    Event *event = cal->head;
    while (event != NULL) {
        Event *next = event->next;
        event_destroy(event);
        event = next;
    }

    cal->head = NULL;
    cal->count = 0;
    cal->next_id = 1;
}

void calendar_destroy(Calendar *cal)
{
    calendar_clear(cal);
    free(cal);
}

int calendar_count(const Calendar *cal)
{
    if (cal == NULL) {
        return 0;
    }
    return cal->count;
}

Event *calendar_find(const Calendar *cal, int id)
{
    if (cal == NULL) {
        return NULL;
    }

    for (Event *event = cal->head; event != NULL; event = event->next) {
        if (event->id == id) {
            return event;
        }
    }
    return NULL;
}

/*
 * Put an event into the list in start time order.
 * The event must not already be in a list.
 */
static void insert_sorted(Calendar *cal, Event *event)
{
    Event *previous = NULL;
    Event *current = cal->head;

    /* Walk forward until we find the first event that starts later. */
    while (current != NULL && dt_compare(current->start, event->start) <= 0) {
        previous = current;
        current = current->next;
    }

    event->next = current;
    if (previous == NULL) {
        cal->head = event;
    } else {
        previous->next = event;
    }
    cal->count++;
}

/* Take an event out of the list without freeing it. Returns NULL if not found. */
static Event *take_out(Calendar *cal, int id)
{
    Event *previous = NULL;
    Event *current = cal->head;

    while (current != NULL && current->id != id) {
        previous = current;
        current = current->next;
    }
    if (current == NULL) {
        return NULL;
    }

    if (previous == NULL) {
        cal->head = current->next;
    } else {
        previous->next = current->next;
    }

    current->next = NULL;
    cal->count--;
    return current;
}

int calendar_add(Calendar *cal, Event *event)
{
    if (cal == NULL || event == NULL) {
        return -1;
    }

    if (event->id > 0) {
        /* The event already has an id, which happens when loading a file. */
        if (calendar_find(cal, event->id) != NULL) {
            return -1;
        }
        if (event->id >= cal->next_id) {
            cal->next_id = event->id + 1;
        }
    } else {
        event->id = cal->next_id;
        cal->next_id++;
    }

    insert_sorted(cal, event);
    return event->id;
}

bool calendar_remove(Calendar *cal, int id)
{
    if (cal == NULL) {
        return false;
    }

    Event *event = take_out(cal, id);
    if (event == NULL) {
        return false;
    }

    event_destroy(event);
    return true;
}

bool calendar_reschedule(Calendar *cal, int id, DateTime start, DateTime end)
{
    if (cal == NULL || !dt_is_valid(start) || !dt_is_valid(end)) {
        return false;
    }
    if (dt_compare(start, end) >= 0) {
        return false;
    }

    Event *event = take_out(cal, id);
    if (event == NULL) {
        return false;
    }

    event->start = start;
    event->end = end;
    insert_sorted(cal, event);
    return true;
}

/* True if text contains part, ignoring case. */
static bool contains_no_case(const char *text, const char *part)
{
    if (part[0] == '\0') {
        return true;
    }

    for (; *text != '\0'; text++) {
        const char *a = text;
        const char *b = part;

        while (*b != '\0'
               && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return true;
        }
    }
    return false;
}

int calendar_list(const Calendar *cal, Event **results, int max)
{
    if (cal == NULL || results == NULL) {
        return 0;
    }

    int found = 0;
    for (Event *event = cal->head; event != NULL && found < max;
         event = event->next) {
        results[found] = event;
        found++;
    }
    return found;
}

int calendar_search_title(const Calendar *cal, const char *text,
                          Event **results, int max)
{
    if (cal == NULL || text == NULL || results == NULL) {
        return 0;
    }

    int found = 0;
    for (Event *event = cal->head; event != NULL && found < max;
         event = event->next) {
        if (contains_no_case(event->title, text)) {
            results[found] = event;
            found++;
        }
    }
    return found;
}

int calendar_search_tag(const Calendar *cal, const char *tag,
                        Event **results, int max)
{
    if (cal == NULL || tag == NULL || results == NULL) {
        return 0;
    }

    int found = 0;
    for (Event *event = cal->head; event != NULL && found < max;
         event = event->next) {
        if (event_has_tag(event, tag)) {
            results[found] = event;
            found++;
        }
    }
    return found;
}

int calendar_search_between(const Calendar *cal, DateTime start, DateTime end,
                            Event **results, int max)
{
    if (cal == NULL || results == NULL) {
        return 0;
    }

    int found = 0;
    for (Event *event = cal->head; event != NULL && found < max;
         event = event->next) {
        /*
         * The list is sorted by start time, so once an event starts at or
         * after the end of the period, so does every event after it.
         */
        if (dt_compare(event->start, end) >= 0) {
            break;
        }
        if (dt_compare(start, event->end) < 0) {
            results[found] = event;
            found++;
        }
    }
    return found;
}

int calendar_conflicts_with(const Calendar *cal, const Event *event,
                            Event **results, int max)
{
    if (cal == NULL || event == NULL || results == NULL) {
        return 0;
    }

    int found = 0;
    for (Event *other = cal->head; other != NULL && found < max;
         other = other->next) {
        if (other == event) {
            continue;
        }
        if (event_overlaps(other, event)) {
            results[found] = other;
            found++;
        }
    }
    return found;
}

int calendar_find_conflicts(const Calendar *cal, Conflict *results, int max)
{
    if (cal == NULL || results == NULL) {
        return 0;
    }

    int found = 0;
    for (Event *a = cal->head; a != NULL && found < max; a = a->next) {
        for (Event *b = a->next; b != NULL && found < max; b = b->next) {
            /*
             * The list is sorted, so b starts at or after a. Once one b starts
             * after a ends, so does every event after it, and we can stop.
             */
            if (dt_compare(b->start, a->end) >= 0) {
                break;
            }

            if (event_overlaps(a, b)) {
                results[found].a = a;
                results[found].b = b;
                found++;
            }
        }
    }
    return found;
}
