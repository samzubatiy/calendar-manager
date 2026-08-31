# calendar-manager

A calendar and event manager written in C. Events are kept in a linked list
sorted by start time, and the program can detect scheduling conflicts, search by
title or tag, edit events, and save and load a calendar from a file. It uses
nothing beyond the C standard library.

```
$ ./build/calendar -f school.txt
calendar. Type help for commands, quit to exit.
> add 2025-03-11T14:00 2025-03-11T16:00 CSE 12 Lab
added #1
> add 2025-03-11T15:00 2025-03-11T16:00 Advising appointment
added #2
warning: this overlaps 1 other event
  #1   2025-03-11 14:00 - 16:00  CSE 12 Lab
> save
saved 2 event(s) to school.txt
```

## Building

You need a C compiler and `make`. There is nothing to install.

```bash
make
```

The program is built at `build/calendar`.

| Command | What it does |
| --- | --- |
| `make` | Build the program |
| `make test` | Build and run the tests |
| `make sanitize` | Run the tests again with memory error checking turned on |
| `make check` | Both of the above |
| `make run` | Build and start the program |
| `make clean` | Delete the build folder |

## Using it

```
calendar [-f FILE] [command ...]
```

If you give it commands they run and the program exits. If you do not, it reads
commands as you type them.

```bash
# Type commands yourself
./build/calendar -f school.txt

# Run one command and exit
./build/calendar -f school.txt "add 2025-03-10T09:00 2025-03-10T10:00 Lecture"
```

Times are written `YYYY-MM-DD HH:MM`. Since that contains a space, you can also
write a time as one word with a `T` in the middle, like `2025-03-10T09:00`,
which is easier when passing commands as arguments.

### Commands

| Command | What it does |
| --- | --- |
| `add <start> <end> <title>` | Add an event and warn if it overlaps another |
| `list` | List every event |
| `between <start> <end>` | List the events in a period |
| `show <id>` | Show one event in full |
| `remove <id>` | Delete an event |
| `retitle <id> <title>` | Rename an event |
| `where <id> <location>` | Set an event's location |
| `move <id> <start> <end>` | Give an event new times |
| `tag <id> <tag>` / `untag <id> <tag>` | Add or remove a tag |
| `search <text>` | Find events whose title contains the text |
| `tagged <tag>` | Find events with a tag |
| `conflicts` | Show every pair of events that overlap |
| `count` | How many events there are |
| `save [<file>]` / `load [<file>]` | Save or load, using the `-f` file by default |
| `clear` | Delete every event |
| `help` / `quit` | Show the commands, or exit |

The title is everything after the two times, so it does not need quotes.

## How it works

**The list.** Events are stored in a singly linked list sorted by start time.
Adding an event walks the list to find the right spot, which takes O(n), but
then every other operation gets the events in time order for free. Listing,
searching a period, and finding conflicts all rely on that order.

**Conflict detection.** Two events conflict if they overlap in time. Events that
only touch, like 9:00-10:00 and 10:00-11:00, do not count. To find every
conflict, the program compares each event with the ones after it and stops as
soon as one starts after the first event ends, because the list is sorted and no
later event can overlap either.

**Adding an event** warns you about overlaps but still adds it. Double booking
is sometimes what you want, so the program reports it rather than refusing.

**Saving and loading.** The file is plain text with one block per event, so you
can read it and edit it by hand. Loading builds a brand new calendar and only
replaces the old one once the whole file has been read, so a damaged file cannot
wipe out the calendar you already have. If the file named with `-f` exists but
cannot be read, the program says which line is wrong and stops rather than
starting empty and overwriting it later.

See [docs/DESIGN.md](docs/DESIGN.md) for more on the data structures and why
they were chosen.

## Files

```
include/     Headers, one per part of the program
src/
  datetime.c Dates and times
  event.c    The Event struct, tags
  calendar.c The sorted linked list, searching, conflicts
  storage.c  Saving and loading
  cli.c      Reading and running commands
  main.c     Startup
tests/       The tests
examples/    An example calendar file
```

## Tests

```bash
make check
```

19 tests covering leap years, reading and writing times, tags, sorted insertion,
rescheduling that has to reorder the list, conflict detection, searching, saving
and loading, damaged files, and every command. They run twice, once normally and
once with AddressSanitizer and UndefinedBehaviorSanitizer turned on to catch
memory mistakes.

## License

MIT. See [LICENSE](LICENSE).
