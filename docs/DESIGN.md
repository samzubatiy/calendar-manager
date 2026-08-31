# Design notes

Short notes on the data structures and the reasons behind them. See the
[README](../README.md) for how to build and use the program.

## The parts

Each part only knows about the ones below it:

```
main.c      startup
cli.c       reading and running commands
storage.c   the file format
calendar.c  the sorted linked list
event.c     the Event struct and tags
datetime.c  dates and times
```

`datetime.c` knows nothing about events, `event.c` knows nothing about the
calendar, and `calendar.c` knows nothing about files or commands. That makes
each part easy to test on its own, and it means the calendar could be given a
different front end without changing anything below `cli.c`.

## Dates and times

`DateTime` is a plain struct holding a year, month, day, hour and minute.

Comparing two of them by hand would mean checking five fields in order and
handling all the awkward cases. Instead, `dt_to_minutes` turns a date into a
single count of minutes since the start of year 1:

```c
long days = days_before_year(dt.year)
          + days_before_month(dt.year, dt.month)
          + dt.day - 1;

return days * 1440 + dt.hour * 60 + dt.minute;
```

That one number does two jobs. Comparing two times becomes comparing two
numbers, instead of checking five fields in order. And working out how long an
event lasts becomes a subtraction, with no need to worry about the event running
past midnight or into the next month.

`days_before_year` is just the pattern of the calendar written out: 365 days a
year, plus one for each leap year that has already passed.

```c
long y = year - 1;
return y * 365 + y / 4 - y / 100 + y / 400;
```

There are no time zones. Every time is a plain wall clock time, which is what a
personal calendar wants. Handling time zones properly needs a database of them
and is a much bigger job.

## Events

An `Event` stores its title, location and tags in fixed size arrays rather than
pointers to memory it has to manage separately. That means one event is a single
allocation, and there is no question about who frees what. The cost is that a
very long title gets cut short, which is a fair trade for a personal calendar.

The `next` pointer that links events together lives inside the struct. This is
what makes the linked list work without allocating a separate node for each
event.

Tags are stored in lower case and compared ignoring case, so `School` and
`school` are the same tag. Removing a tag moves the last tag into the gap
instead of shifting everything down, since the order of tags does not matter.

## The calendar

The calendar is a singly linked list of events sorted by start time.

Adding an event walks the list until it finds the first event that starts later,
then links the new event in ahead of it. That walk is O(n).

Paying O(n) on every insert sounds bad, but it buys a lot:

| Operation | With a sorted list |
| --- | --- |
| List every event in time order | Just walk the list |
| Find events in a period | Walk, and stop early once past the end |
| Find conflicts | Compare neighbours, stop early |

An unsorted list would make adding O(1) but would need a sort for every one of
those. A calendar is read far more often than it is written, and a personal one
never gets very big, so sorting once on insert is the better trade.

The one thing a linked list is bad at is finding an event by id, which has to
walk the list. A hash table would fix that, but with a few hundred events it
does not matter, and adding one would mean keeping two structures in step.

Rescheduling an event takes it out of the list, changes its times, and puts it
back in. That is simpler than trying to move it in place, and it cannot leave
the list out of order. There is deliberately no separate command to nudge an
event by a few minutes: `move` already does the job, and having one way to
change an event's times keeps the code smaller.

## Finding conflicts

Two events conflict if they overlap. Both are treated as running from the start
up to but not including the end, so 9:00-10:00 and 10:00-11:00 do not conflict.

```c
bool event_overlaps(const Event *a, const Event *b)
{
    return dt_compare(a->start, b->end) < 0 && dt_compare(b->start, a->end) < 0;
}
```

The obvious way to find every conflict is to compare all pairs of events. The
program does something slightly better by using the sorted order:

```
for each event a:
    for each event b after a:
        if b starts at or after a ends:
            stop looking at this a
        otherwise a and b overlap
```

Because the list is sorted, `b` always starts at or after `a`, so the two
overlap exactly when `b` starts before `a` ends. And once one `b` starts too
late, so does every event after it, so the inner loop can stop. On a calendar
where nothing overlaps, that inner loop stops immediately.

The search functions all take an array from the caller and return how many
events they wrote into it. If the answer equals the size of the array there may
be more that did not fit, and the command line says so rather than pretending it
showed everything.

## The file format

```
# calendar v1
EVENT
id=3
title=Team standup
location=Zoom
start=2025-03-10 09:00
end=2025-03-10 09:30
tags=work,standup
END
```

Plain text rather than writing the structs straight to disk. A raw dump would be
faster but unreadable, impossible to fix by hand, and would break if the struct
ever changed. Naming each field also means an unknown field can be skipped, so
an older program can still read a newer file.

Values do not need escaping. Each line is read whole and split at the first `=`,
so a title can contain `=` or `,` without trouble, and a newline cannot get into
a title in the first place because input is read one line at a time.

Loading builds a completely new calendar and only swaps it in once the whole
file has been read. If the file is damaged, the function returns `NULL` with a
message naming the line, and the calendar already in memory is untouched.

Starting the program with `-f` follows the same rule. If the file is not there
the calendar simply starts empty, which is how a new one begins. If the file is
there but will not load, the program prints the problem and stops, because
carrying on would hide the damage and the next `save` would write over it.

## Tests

One test program, no framework to install. Each test is a function in a table at
the bottom of `tests/test_main.c`, and `CHECK` records the test name and line
number of anything that fails but keeps going, so one broken thing does not hide
the rest.

The tests run twice. `make test` builds normally. `make sanitize` rebuilds with
AddressSanitizer and UndefinedBehaviorSanitizer, which watch for memory mistakes
while the tests run. That second run has already earned its place: it caught a
bug where removing an event's only tag copied a piece of memory onto itself, and
the normal build ran that same case without complaining.

The tests aim at the edges rather than at every line: leap years including the
1900 and 2000 rules, times that fail to parse as well as ones that work, events
that only touch without overlapping, rescheduling that has to move an event to a
different place in the list, three events that all overlap giving three pairs
rather than six, a file with a bad id that must be refused rather than quietly
renumbered, and a damaged file that must not destroy a good calendar.
