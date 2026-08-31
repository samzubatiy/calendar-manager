#include "datetime.h"

#include <ctype.h>
#include <stdio.h>

/* Days in each month of a normal year. Index 0 is unused. */
static const int MONTH_LENGTH[13] = {
    0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

bool dt_is_leap_year(int year)
{
    if (year % 400 == 0) {
        return true;
    }
    if (year % 100 == 0) {
        return false;
    }
    return year % 4 == 0;
}

int dt_days_in_month(int year, int month)
{
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && dt_is_leap_year(year)) {
        return 29;
    }
    return MONTH_LENGTH[month];
}

bool dt_is_valid(DateTime dt)
{
    if (dt.year < 1 || dt.month < 1 || dt.month > 12) {
        return false;
    }
    if (dt.day < 1 || dt.day > dt_days_in_month(dt.year, dt.month)) {
        return false;
    }
    if (dt.hour < 0 || dt.hour > 23) {
        return false;
    }
    return dt.minute >= 0 && dt.minute <= 59;
}

/*
 * Days from the start of year 1 to the start of this year.
 * That is 365 per year, plus one for every leap year before it.
 */
static long days_before_year(int year)
{
    long y = year - 1;
    return y * 365 + y / 4 - y / 100 + y / 400;
}

/* Days from the start of the year to the start of the month. */
static long days_before_month(int year, int month)
{
    long days = 0;

    for (int m = 1; m < month; m++) {
        days += dt_days_in_month(year, m);
    }
    return days;
}

long dt_to_minutes(DateTime dt)
{
    long days = days_before_year(dt.year)
              + days_before_month(dt.year, dt.month)
              + dt.day - 1;

    return days * 1440 + dt.hour * 60 + dt.minute;
}

int dt_compare(DateTime a, DateTime b)
{
    long left = dt_to_minutes(a);
    long right = dt_to_minutes(b);

    if (left < right) {
        return -1;
    }
    if (left > right) {
        return 1;
    }
    return 0;
}

bool dt_same_day(DateTime a, DateTime b)
{
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

/* Read exactly count digits and return where they end, or NULL. */
static const char *read_number(const char *text, int count, int *out)
{
    int value = 0;

    for (int i = 0; i < count; i++) {
        if (!isdigit((unsigned char)text[i])) {
            return NULL;
        }
        value = value * 10 + (text[i] - '0');
    }

    *out = value;
    return text + count;
}

bool dt_parse(const char *text, DateTime *out)
{
    if (text == NULL || out == NULL) {
        return false;
    }

    while (isspace((unsigned char)*text)) {
        text++;
    }

    DateTime dt;
    text = read_number(text, 4, &dt.year);
    if (text == NULL || *text++ != '-') {
        return false;
    }
    text = read_number(text, 2, &dt.month);
    if (text == NULL || *text++ != '-') {
        return false;
    }
    text = read_number(text, 2, &dt.day);
    if (text == NULL || (*text != ' ' && *text != 'T')) {
        return false;
    }
    text++;
    text = read_number(text, 2, &dt.hour);
    if (text == NULL || *text++ != ':') {
        return false;
    }
    text = read_number(text, 2, &dt.minute);
    if (text == NULL) {
        return false;
    }

    while (isspace((unsigned char)*text)) {
        text++;
    }
    if (*text != '\0' || !dt_is_valid(dt)) {
        return false;
    }

    *out = dt;
    return true;
}

char *dt_format(DateTime dt, char *buf, size_t buflen)
{
    snprintf(buf, buflen, "%04d-%02d-%02d %02d:%02d",
             dt.year, dt.month, dt.day, dt.hour, dt.minute);
    return buf;
}
