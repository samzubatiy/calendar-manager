/* Dates and times, to the minute. */

#ifndef DATETIME_H
#define DATETIME_H

#include <stdbool.h>
#include <stddef.h>

/* Size of the buffer dt_format needs: "YYYY-MM-DD HH:MM" plus a terminator. */
#define DT_STRING_LEN 17

typedef struct {
    int year;
    int month;   /* 1 to 12 */
    int day;     /* 1 to 31 */
    int hour;    /* 0 to 23 */
    int minute;  /* 0 to 59 */
} DateTime;

/* True if the year is a leap year. */
bool dt_is_leap_year(int year);

/* Days in the month. Returns 0 if the month is out of range. */
int dt_days_in_month(int year, int month);

/* True if every field holds a real date and time. */
bool dt_is_valid(DateTime dt);

/* Read "YYYY-MM-DD HH:MM". A 'T' may be used instead of the space. */
bool dt_parse(const char *text, DateTime *out);

/* Write "YYYY-MM-DD HH:MM" into buf and return buf. */
char *dt_format(DateTime dt, char *buf, size_t buflen);

/* Minutes since the start of year 1. Lets us compare and subtract times. */
long dt_to_minutes(DateTime dt);

/* Negative if a is earlier, 0 if they are equal, positive if a is later. */
int dt_compare(DateTime a, DateTime b);

/* True if the two times fall on the same day. */
bool dt_same_day(DateTime a, DateTime b);

#endif
