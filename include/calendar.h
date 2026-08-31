/*
 * A calendar: a linked list of events kept sorted by start time.
 * The calendar owns every event in it and frees them when it is destroyed.
 */

#ifndef CALENDAR_H
#define CALENDAR_H

#include <stdbool.h>

#include "event.h"

typedef struct {
    Event *head;   /* First event, or NULL when the calendar is empty. */
    int count;
    int next_id;   /* The id the next added event will get. */
} Calendar;

/* Two events that overlap in time. */
typedef struct {
    Event *a;
    Event *b;
} Conflict;

/* Make an empty calendar, or NULL if there is no memory. */
Calendar *calendar_create(void);

/* Free the calendar and every event in it. */
void calendar_destroy(Calendar *cal);

/* Remove every event but keep the calendar itself. */
void calendar_clear(Calendar *cal);

/*
 * Insert an event in start time order. The calendar takes ownership of it.
 * Returns the event's id, or -1 if it could not be added, in which case the
 * caller still owns the event.
 */
int calendar_add(Calendar *cal, Event *event);

/* Delete an event. Returns false if no event has that id. */
bool calendar_remove(Calendar *cal, int id);

/* Find an event by id, or NULL if there is none. */
Event *calendar_find(const Calendar *cal, int id);

/* How many events the calendar holds. */
int calendar_count(const Calendar *cal);

/*
 * Give an event a new start and end, moving it to keep the list sorted.
 * Returns false if the id is unknown or the end is not after the start.
 */
bool calendar_reschedule(Calendar *cal, int id, DateTime start, DateTime end);

/*
 * The five functions below fill results with at most max events and return
 * how many they wrote. If the answer is max there may be more that did not
 * fit in the array the caller gave.
 */

/* Every event, in start time order. */
int calendar_list(const Calendar *cal, Event **results, int max);

/* Events whose title contains text. Case does not matter. */
int calendar_search_title(const Calendar *cal, const char *text,
                          Event **results, int max);

/* Events that have the given tag. */
int calendar_search_tag(const Calendar *cal, const char *tag,
                        Event **results, int max);

/* Events that overlap the period from start to end. */
int calendar_search_between(const Calendar *cal, DateTime start, DateTime end,
                            Event **results, int max);

/*
 * Events already on the calendar that overlap the given event.
 * The event does not have to be on the calendar itself, which is what lets
 * a caller check for clashes before deciding to add it.
 */
int calendar_conflicts_with(const Calendar *cal, const Event *event,
                            Event **results, int max);

/* Every pair of events on the calendar that overlap. */
int calendar_find_conflicts(const Calendar *cal, Conflict *results, int max);

#endif
