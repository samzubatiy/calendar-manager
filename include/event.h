/* One event on the calendar. */

#ifndef EVENT_H
#define EVENT_H

#include <stdbool.h>

#include "datetime.h"

#define EVENT_TITLE_MAX 128
#define EVENT_LOCATION_MAX 128
#define EVENT_TAG_MAX 32
#define EVENT_TAGS_MAX 8

typedef struct Event {
    int id;
    char title[EVENT_TITLE_MAX];
    char location[EVENT_LOCATION_MAX];
    DateTime start;
    DateTime end;
    char tags[EVENT_TAGS_MAX][EVENT_TAG_MAX];
    int tag_count;
    struct Event *next;   /* The next event in the calendar's list. */
} Event;

/*
 * Make a new event. location may be NULL.
 * Returns NULL if the title is empty or the end is not after the start.
 */
Event *event_create(const char *title, const char *location,
                    DateTime start, DateTime end);

/* Free one event. */
void event_destroy(Event *event);

/* How many minutes the event lasts. */
long event_duration(const Event *event);

/* Replace the title. Returns false if it is empty. */
bool event_set_title(Event *event, const char *title);

/* Replace the location. */
void event_set_location(Event *event, const char *location);

/*
 * Add a tag. Tags are stored in lower case.
 * Returns false if the tag is empty, already there, or there is no room.
 */
bool event_add_tag(Event *event, const char *tag);

/* Remove a tag. Returns false if the event does not have it. */
bool event_remove_tag(Event *event, const char *tag);

/* True if the event has this tag. Case does not matter. */
bool event_has_tag(const Event *event, const char *tag);

/*
 * True if the two events overlap in time.
 * Events that just touch, like 9:00-10:00 and 10:00-11:00, do not overlap.
 */
bool event_overlaps(const Event *a, const Event *b);

#endif
