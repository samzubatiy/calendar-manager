/*
 * The tests.
 *
 * Every test is a function listed in the table at the bottom of the file.
 * CHECK records a failure and keeps going, so one broken thing does not hide
 * the rest. The program exits with a non zero status if anything failed.
 */

#include <stdio.h>
#include <string.h>

#include "calendar.h"
#include "cli.h"
#include "storage.h"

static int checks_done;
static int checks_failed;
static const char *test_name;

static void check(bool passed, const char *text, int line)
{
    checks_done++;

    if (!passed) {
        checks_failed++;
        fprintf(stderr, "  FAIL %s line %d: %s\n", test_name, line, text);
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

/* Build a DateTime without writing out the braces every time. */
static DateTime at(int year, int month, int day, int hour, int minute)
{
    DateTime dt;

    dt.year = year;
    dt.month = month;
    dt.day = day;
    dt.hour = hour;
    dt.minute = minute;
    return dt;
}

/* True if a DateTime holds exactly these values. */
static bool same_time(DateTime dt, int year, int month, int day,
                      int hour, int minute)
{
    return dt.year == year && dt.month == month && dt.day == day
        && dt.hour == hour && dt.minute == minute;
}

/* Add an event to a calendar and return its id. */
static int add(Calendar *cal, const char *title, DateTime start, DateTime end)
{
    Event *event = event_create(title, NULL, start, end);
    int id = calendar_add(cal, event);

    if (id < 0) {
        event_destroy(event);
    }
    return id;
}

static void test_leap_years(void)
{
    CHECK(dt_is_leap_year(2024));
    CHECK(dt_is_leap_year(2000));
    CHECK(!dt_is_leap_year(1900));
    CHECK(!dt_is_leap_year(2025));

    CHECK(dt_days_in_month(2024, 2) == 29);
    CHECK(dt_days_in_month(2025, 2) == 28);
    CHECK(dt_days_in_month(2025, 4) == 30);
    CHECK(dt_days_in_month(2025, 12) == 31);
    CHECK(dt_days_in_month(2025, 13) == 0);
}

static void test_valid_times(void)
{
    CHECK(dt_is_valid(at(2025, 3, 10, 9, 0)));
    CHECK(dt_is_valid(at(2024, 2, 29, 23, 59)));

    CHECK(!dt_is_valid(at(2025, 2, 29, 0, 0)));
    CHECK(!dt_is_valid(at(2025, 13, 1, 0, 0)));
    CHECK(!dt_is_valid(at(2025, 0, 1, 0, 0)));
    CHECK(!dt_is_valid(at(2025, 1, 32, 0, 0)));
    CHECK(!dt_is_valid(at(2025, 1, 1, 24, 0)));
    CHECK(!dt_is_valid(at(2025, 1, 1, 0, 60)));
}

static void test_reading_times(void)
{
    DateTime dt;

    CHECK(dt_parse("2025-03-10 09:30", &dt));
    CHECK(same_time(dt, 2025, 3, 10, 9, 30));

    CHECK(dt_parse("2025-03-10T09:30", &dt));
    CHECK(same_time(dt, 2025, 3, 10, 9, 30));

    CHECK(dt_parse("  2025-03-10 09:30  ", &dt));
    CHECK(same_time(dt, 2025, 3, 10, 9, 30));

    CHECK(!dt_parse("2025-3-10 09:30", &dt));
    CHECK(!dt_parse("2025-03-10", &dt));
    CHECK(!dt_parse("2025-02-30 09:30", &dt));
    CHECK(!dt_parse("2025-03-10 09:30 extra", &dt));
    CHECK(!dt_parse("", &dt));

    char text[DT_STRING_LEN];
    CHECK(strcmp(dt_format(at(2025, 3, 10, 9, 5), text, sizeof(text)),
                 "2025-03-10 09:05") == 0);
}

static void test_comparing_times(void)
{
    CHECK(dt_compare(at(2025, 1, 1, 0, 0), at(2025, 1, 1, 0, 1)) < 0);
    CHECK(dt_compare(at(2025, 1, 1, 0, 1), at(2025, 1, 1, 0, 0)) > 0);
    CHECK(dt_compare(at(2025, 1, 1, 0, 0), at(2025, 1, 1, 0, 0)) == 0);

    /* Comparing across days, months and years must work too. */
    CHECK(dt_compare(at(2025, 3, 10, 23, 59), at(2025, 3, 11, 0, 0)) < 0);
    CHECK(dt_compare(at(2025, 2, 28, 0, 0), at(2025, 3, 1, 0, 0)) < 0);
    CHECK(dt_compare(at(2024, 2, 29, 0, 0), at(2024, 3, 1, 0, 0)) < 0);
    CHECK(dt_compare(at(2025, 12, 31, 23, 0), at(2026, 1, 1, 0, 0)) < 0);

    /* Minute counts let us work out how long something lasts. */
    CHECK(dt_to_minutes(at(2025, 3, 10, 10, 0))
          - dt_to_minutes(at(2025, 3, 10, 9, 0)) == 60);
    CHECK(dt_to_minutes(at(2025, 3, 11, 9, 0))
          - dt_to_minutes(at(2025, 3, 10, 9, 0)) == 24 * 60);

    /* A leap year is one day longer than the year before it. */
    CHECK(dt_to_minutes(at(2025, 1, 1, 0, 0))
          - dt_to_minutes(at(2024, 1, 1, 0, 0)) == 366 * 24 * 60);
    CHECK(dt_to_minutes(at(2024, 1, 1, 0, 0))
          - dt_to_minutes(at(2023, 1, 1, 0, 0)) == 365 * 24 * 60);

    CHECK(dt_same_day(at(2025, 3, 10, 9, 0), at(2025, 3, 10, 23, 0)));
    CHECK(!dt_same_day(at(2025, 3, 10, 9, 0), at(2025, 3, 11, 9, 0)));
}

static void test_making_events(void)
{
    Event *event = event_create("Standup", "Zoom", at(2025, 3, 10, 9, 0),
                                at(2025, 3, 10, 9, 30));

    CHECK(event != NULL);
    CHECK(strcmp(event->title, "Standup") == 0);
    CHECK(strcmp(event->location, "Zoom") == 0);
    CHECK(event_duration(event) == 30);
    CHECK(event->next == NULL);
    event_destroy(event);

    /* An empty title, no length, or a backwards time are all refused. */
    CHECK(event_create("", NULL, at(2025, 3, 10, 9, 0),
                       at(2025, 3, 10, 9, 30)) == NULL);
    CHECK(event_create("X", NULL, at(2025, 3, 10, 9, 0),
                       at(2025, 3, 10, 9, 0)) == NULL);
    CHECK(event_create("X", NULL, at(2025, 3, 10, 10, 0),
                       at(2025, 3, 10, 9, 0)) == NULL);
    CHECK(event_create("X", NULL, at(2025, 2, 30, 9, 0),
                       at(2025, 3, 10, 9, 0)) == NULL);
}

static void test_tags(void)
{
    Event *event = event_create("Lecture", NULL, at(2025, 3, 10, 9, 0),
                                at(2025, 3, 10, 10, 0));

    CHECK(event_add_tag(event, "School"));
    CHECK(event_has_tag(event, "school"));
    CHECK(event_has_tag(event, "SCHOOL"));
    CHECK(!event_add_tag(event, "school"));
    CHECK(!event_add_tag(event, ""));
    CHECK(event->tag_count == 1);

    CHECK(event_add_tag(event, "cse"));
    CHECK(event->tag_count == 2);

    /* Removing the first tag must leave the other one alone. */
    CHECK(event_remove_tag(event, "SCHOOL"));
    CHECK(!event_has_tag(event, "school"));
    CHECK(event_has_tag(event, "cse"));
    CHECK(event->tag_count == 1);
    CHECK(!event_remove_tag(event, "school"));

    /* Removing the only tag must leave the event with none. */
    CHECK(event_remove_tag(event, "cse"));
    CHECK(event->tag_count == 0);
    CHECK(!event_has_tag(event, "cse"));

    /* Tags stop being accepted once the event is full. */
    for (int i = 0; i < EVENT_TAGS_MAX; i++) {
        char tag[16];
        snprintf(tag, sizeof(tag), "tag%d", i);
        event_add_tag(event, tag);
    }
    CHECK(event->tag_count == EVENT_TAGS_MAX);
    CHECK(!event_add_tag(event, "one-too-many"));

    event_destroy(event);
}

static void test_overlapping(void)
{
    Event *a = event_create("A", NULL, at(2025, 3, 10, 9, 0),
                            at(2025, 3, 10, 10, 0));
    Event *b = event_create("B", NULL, at(2025, 3, 10, 9, 30),
                            at(2025, 3, 10, 10, 30));
    Event *c = event_create("C", NULL, at(2025, 3, 10, 10, 0),
                            at(2025, 3, 10, 11, 0));
    Event *d = event_create("D", NULL, at(2025, 3, 10, 9, 15),
                            at(2025, 3, 10, 9, 45));

    CHECK(event_overlaps(a, b));
    CHECK(event_overlaps(b, a));

    /* Events that only touch at 10:00 do not overlap. */
    CHECK(!event_overlaps(a, c));

    /* One event completely inside another does overlap. */
    CHECK(event_overlaps(a, d));

    event_destroy(a);
    event_destroy(b);
    event_destroy(c);
    event_destroy(d);
}

static void test_sorted_order(void)
{
    Calendar *cal = calendar_create();
    Event *results[16];

    /* Add them out of order and check the list sorts them. */
    int late = add(cal, "Late", at(2025, 3, 10, 15, 0), at(2025, 3, 10, 16, 0));
    int early = add(cal, "Early", at(2025, 3, 10, 8, 0), at(2025, 3, 10, 9, 0));
    int middle = add(cal, "Middle", at(2025, 3, 10, 12, 0),
                     at(2025, 3, 10, 13, 0));

    CHECK(calendar_count(cal) == 3);
    CHECK(cal->head->id == early);
    CHECK(cal->head->next->id == middle);
    CHECK(cal->head->next->next->id == late);
    CHECK(cal->head->next->next->next == NULL);

    CHECK(calendar_find(cal, middle) != NULL);
    CHECK(calendar_find(cal, 999) == NULL);

    /* Listing hands back the same order the list is stored in. */
    CHECK(calendar_list(cal, results, 16) == 3);
    CHECK(results[0]->id == early);
    CHECK(results[1]->id == middle);
    CHECK(results[2]->id == late);

    /* It never writes past the size the caller asked for. */
    CHECK(calendar_list(cal, results, 2) == 2);

    calendar_destroy(cal);
}

static void test_changing_events(void)
{
    Calendar *cal = calendar_create();

    int first = add(cal, "First", at(2025, 3, 10, 8, 0), at(2025, 3, 10, 9, 0));
    int second = add(cal, "Second", at(2025, 3, 10, 12, 0),
                     at(2025, 3, 10, 13, 0));

    /* Moving an event to an earlier time must move it up the list. */
    CHECK(calendar_reschedule(cal, second, at(2025, 3, 10, 6, 0),
                              at(2025, 3, 10, 7, 0)));
    CHECK(cal->head->id == second);
    CHECK(cal->head->next->id == first);

    /* A backwards time is refused and nothing changes. */
    CHECK(!calendar_reschedule(cal, second, at(2025, 3, 10, 8, 0),
                               at(2025, 3, 10, 7, 0)));
    CHECK(cal->head->id == second);
    CHECK(!calendar_reschedule(cal, 999, at(2025, 3, 10, 8, 0),
                               at(2025, 3, 10, 9, 0)));

    /* Moving it back later must reorder the list again. */
    CHECK(calendar_reschedule(cal, second, at(2025, 3, 10, 12, 0),
                              at(2025, 3, 10, 13, 0)));
    CHECK(cal->head->id == first);

    CHECK(event_set_title(calendar_find(cal, first), "Renamed"));
    CHECK(strcmp(calendar_find(cal, first)->title, "Renamed") == 0);
    CHECK(!event_set_title(calendar_find(cal, first), ""));

    CHECK(calendar_remove(cal, first));
    CHECK(!calendar_remove(cal, first));
    CHECK(calendar_count(cal) == 1);
    CHECK(cal->head->id == second);

    /* Removing the last event must leave an empty but usable calendar. */
    CHECK(calendar_remove(cal, second));
    CHECK(calendar_count(cal) == 0);
    CHECK(cal->head == NULL);
    CHECK(add(cal, "After", at(2025, 3, 10, 9, 0), at(2025, 3, 10, 10, 0)) > 0);

    calendar_clear(cal);
    CHECK(calendar_count(cal) == 0);
    CHECK(cal->head == NULL);

    calendar_destroy(cal);
}

static void test_finding_conflicts(void)
{
    Calendar *cal = calendar_create();
    Conflict conflicts[16];

    add(cal, "A", at(2025, 3, 10, 9, 0), at(2025, 3, 10, 10, 0));
    add(cal, "B", at(2025, 3, 10, 9, 30), at(2025, 3, 10, 10, 30));
    add(cal, "C", at(2025, 3, 10, 11, 0), at(2025, 3, 10, 12, 0));

    int count = calendar_find_conflicts(cal, conflicts, 16);
    CHECK(count == 1);
    if (count == 1) {
        CHECK(strcmp(conflicts[0].a->title, "A") == 0);
        CHECK(strcmp(conflicts[0].b->title, "B") == 0);
    }

    /* Three events that all overlap give three pairs, not six. */
    add(cal, "D", at(2025, 3, 10, 9, 45), at(2025, 3, 10, 10, 15));
    CHECK(calendar_find_conflicts(cal, conflicts, 16) == 3);

    /* The result never goes past the size the caller asked for. */
    CHECK(calendar_find_conflicts(cal, conflicts, 2) == 2);

    calendar_destroy(cal);
}

static void test_checking_before_adding(void)
{
    Calendar *cal = calendar_create();
    Event *results[16];

    add(cal, "Lecture", at(2025, 3, 10, 9, 0), at(2025, 3, 10, 10, 0));
    add(cal, "Lunch", at(2025, 3, 10, 12, 0), at(2025, 3, 10, 13, 0));

    Event *clashing = event_create("Interview", NULL, at(2025, 3, 10, 9, 30),
                                   at(2025, 3, 10, 10, 30));
    CHECK(calendar_conflicts_with(cal, clashing, results, 16) == 1);

    /* Checking must not add the event. */
    CHECK(calendar_count(cal) == 2);
    event_destroy(clashing);

    Event *free_slot = event_create("Coffee", NULL, at(2025, 3, 10, 10, 30),
                                    at(2025, 3, 10, 11, 0));
    CHECK(calendar_conflicts_with(cal, free_slot, results, 16) == 0);
    event_destroy(free_slot);

    calendar_destroy(cal);
}

static void test_searching(void)
{
    Calendar *cal = calendar_create();
    Event *results[16];

    int lecture = add(cal, "CSE 12 Lecture", at(2025, 3, 10, 9, 0),
                      at(2025, 3, 10, 10, 0));
    int lab = add(cal, "CSE 12 Lab", at(2025, 3, 11, 9, 0),
                  at(2025, 3, 11, 11, 0));
    add(cal, "Dentist", at(2025, 3, 12, 9, 0), at(2025, 3, 12, 10, 0));

    event_add_tag(calendar_find(cal, lecture), "school");
    event_add_tag(calendar_find(cal, lab), "school");

    CHECK(calendar_search_title(cal, "cse", results, 16) == 2);
    CHECK(calendar_search_title(cal, "LECTURE", results, 16) == 1);
    CHECK(calendar_search_title(cal, "nothing here", results, 16) == 0);

    /* Empty text matches everything. */
    CHECK(calendar_search_title(cal, "", results, 16) == 3);

    /* Results come back in start order because the list is sorted. */
    CHECK(calendar_search_title(cal, "cse", results, 16) == 2);
    CHECK(results[0]->id == lecture);
    CHECK(results[1]->id == lab);

    CHECK(calendar_search_tag(cal, "SCHOOL", results, 16) == 2);
    CHECK(calendar_search_tag(cal, "personal", results, 16) == 0);

    /* Searching a period leaves out events outside it. */
    CHECK(calendar_search_between(cal, at(2025, 3, 10, 0, 0),
                                  at(2025, 3, 12, 0, 0), results, 16) == 2);
    CHECK(calendar_search_between(cal, at(2025, 4, 1, 0, 0),
                                  at(2025, 5, 1, 0, 0), results, 16) == 0);

    /* An event that only touches the edge of the period is left out. */
    CHECK(calendar_search_between(cal, at(2025, 3, 10, 10, 0),
                                  at(2025, 3, 10, 23, 0), results, 16) == 0);

    calendar_destroy(cal);
}

static const char *TEST_FILE = "build/test-calendar.txt";

static void test_saving_and_loading(void)
{
    char message[STORAGE_ERROR_MAX];

    Calendar *cal = calendar_create();
    int lecture = add(cal, "CSE 12 Lecture", at(2025, 3, 10, 9, 0),
                      at(2025, 3, 10, 10, 0));

    Event *event = calendar_find(cal, lecture);
    event_set_location(event, "Center Hall");
    event_add_tag(event, "school");
    event_add_tag(event, "cse");

    add(cal, "Dinner", at(2025, 3, 10, 18, 0), at(2025, 3, 10, 20, 0));

    CHECK(storage_save(cal, TEST_FILE, message, sizeof(message)));

    Calendar *loaded = storage_load(TEST_FILE, message, sizeof(message));
    CHECK(loaded != NULL);

    if (loaded != NULL) {
        CHECK(calendar_count(loaded) == 2);

        const Event *back = calendar_find(loaded, lecture);
        CHECK(back != NULL);

        if (back != NULL) {
            CHECK(strcmp(back->title, "CSE 12 Lecture") == 0);
            CHECK(strcmp(back->location, "Center Hall") == 0);
            CHECK(dt_compare(back->start, at(2025, 3, 10, 9, 0)) == 0);
            CHECK(dt_compare(back->end, at(2025, 3, 10, 10, 0)) == 0);
            CHECK(back->tag_count == 2);
            CHECK(event_has_tag(back, "school"));
            CHECK(event_has_tag(back, "cse"));
        }

        /* Ids are kept, so a new event gets a fresh one. */
        CHECK(add(loaded, "New", at(2025, 3, 20, 9, 0),
                  at(2025, 3, 20, 10, 0)) > lecture);
        calendar_destroy(loaded);
    }

    calendar_destroy(cal);
    remove(TEST_FILE);
}

static void test_titles_with_punctuation(void)
{
    char message[STORAGE_ERROR_MAX];

    Calendar *cal = calendar_create();
    int id = add(cal, "Meet Bob = talk, plan", at(2025, 3, 10, 9, 0),
                 at(2025, 3, 10, 10, 0));

    CHECK(storage_save(cal, TEST_FILE, message, sizeof(message)));

    Calendar *loaded = storage_load(TEST_FILE, message, sizeof(message));
    CHECK(loaded != NULL);

    if (loaded != NULL) {
        const Event *back = calendar_find(loaded, id);
        CHECK(back != NULL);
        if (back != NULL) {
            CHECK(strcmp(back->title, "Meet Bob = talk, plan") == 0);
        }
        calendar_destroy(loaded);
    }

    calendar_destroy(cal);
    remove(TEST_FILE);
}

static void test_empty_calendar_file(void)
{
    char message[STORAGE_ERROR_MAX];

    Calendar *cal = calendar_create();
    CHECK(storage_save(cal, TEST_FILE, message, sizeof(message)));

    Calendar *loaded = storage_load(TEST_FILE, message, sizeof(message));
    CHECK(loaded != NULL);

    if (loaded != NULL) {
        CHECK(calendar_count(loaded) == 0);
        calendar_destroy(loaded);
    }

    calendar_destroy(cal);
    remove(TEST_FILE);
}

static void test_bad_files(void)
{
    char message[STORAGE_ERROR_MAX];

    /* A file that is not there is an error, not a crash. */
    CHECK(storage_load("build/no-such-file.txt", message, sizeof(message))
          == NULL);
    CHECK(message[0] != '\0');

    FILE *file = fopen(TEST_FILE, "w");
    fprintf(file, "# calendar v1\n"
                  "EVENT\n"
                  "id=1\n"
                  "title=Broken\n"
                  "start=not a time\n"
                  "END\n");
    fclose(file);

    CHECK(storage_load(TEST_FILE, message, sizeof(message)) == NULL);
    CHECK(strstr(message, "line 5") != NULL);

    file = fopen(TEST_FILE, "w");
    fprintf(file, "# calendar v1\n"
                  "EVENT\n"
                  "id=1\n"
                  "title=No end line\n"
                  "start=2025-03-10 09:00\n"
                  "end=2025-03-10 10:00\n");
    fclose(file);

    CHECK(storage_load(TEST_FILE, message, sizeof(message)) == NULL);

    /* An event with no title is refused. */
    file = fopen(TEST_FILE, "w");
    fprintf(file, "# calendar v1\n"
                  "EVENT\n"
                  "id=1\n"
                  "start=2025-03-10 09:00\n"
                  "end=2025-03-10 10:00\n"
                  "END\n");
    fclose(file);

    CHECK(storage_load(TEST_FILE, message, sizeof(message)) == NULL);

    remove(TEST_FILE);
}

/* A file with a bad id must be refused, not quietly given a new one. */
static void test_bad_id_in_file(void)
{
    char message[STORAGE_ERROR_MAX];

    FILE *file = fopen(TEST_FILE, "w");
    fprintf(file, "# calendar v1\n"
                  "EVENT\n"
                  "id=abc\n"
                  "title=Bad id\n"
                  "start=2025-03-10 09:00\n"
                  "end=2025-03-10 10:00\n"
                  "END\n");
    fclose(file);

    CHECK(storage_load(TEST_FILE, message, sizeof(message)) == NULL);
    CHECK(strstr(message, "bad id") != NULL);

    remove(TEST_FILE);
}

/* A title too long for the buffer is shortened, and add says so. */
static void test_long_title(void)
{
    Calendar *cal = calendar_create();
    Session session;

    FILE *quiet = fopen("/dev/null", "w");
    cli_start(&session, cal, NULL, quiet != NULL ? quiet : stderr);

    char line[2048];
    snprintf(line, sizeof(line), "add 2025-03-10T09:00 2025-03-10T10:00");

    for (int i = 0; i < 60; i++) {
        strncat(line, " word", sizeof(line) - strlen(line) - 1);
    }

    /* The command still works; the title is simply cut to fit. */
    CHECK(cli_run(&session, line));
    CHECK(calendar_count(session.cal) == 1);
    CHECK(strlen(calendar_find(session.cal, 1)->title) < EVENT_TITLE_MAX);

    if (quiet != NULL) {
        fclose(quiet);
    }
    calendar_destroy(session.cal);
}

static void test_commands(void)
{
    Calendar *cal = calendar_create();
    Session session;

    /* Send the output to a file we throw away so the tests stay quiet. */
    FILE *quiet = fopen("/dev/null", "w");
    cli_start(&session, cal, NULL, quiet != NULL ? quiet : stderr);

    CHECK(cli_run(&session, "add 2025-03-10T09:00 2025-03-10T10:00 Lecture"));
    CHECK(calendar_count(session.cal) == 1);

    /* A time written as two words works too. */
    CHECK(cli_run(&session, "add 2025-03-11 09:00 2025-03-11 10:00 Lab"));
    CHECK(calendar_count(session.cal) == 2);

    /* The title is everything after the two times. */
    CHECK(strcmp(calendar_find(session.cal, 2)->title, "Lab") == 0);
    CHECK(cli_run(&session, "add 2025-03-12T09:00 2025-03-12T10:00 Office Hours"));
    CHECK(strcmp(calendar_find(session.cal, 3)->title, "Office Hours") == 0);

    CHECK(cli_run(&session, "tag 1 school"));
    CHECK(event_has_tag(calendar_find(session.cal, 1), "school"));
    CHECK(cli_run(&session, "untag 1 school"));
    CHECK(!event_has_tag(calendar_find(session.cal, 1), "school"));

    CHECK(cli_run(&session, "where 1 Center Hall"));
    CHECK(strcmp(calendar_find(session.cal, 1)->location, "Center Hall") == 0);

    CHECK(cli_run(&session, "retitle 1 New Name"));
    CHECK(strcmp(calendar_find(session.cal, 1)->title, "New Name") == 0);

    CHECK(cli_run(&session, "move 2 2025-03-11T14:00 2025-03-11T15:00"));
    CHECK(dt_compare(calendar_find(session.cal, 2)->start,
                     at(2025, 3, 11, 14, 0)) == 0);

    CHECK(cli_run(&session, "list"));
    CHECK(cli_run(&session, "between 2025-03-10T00:00 2025-03-11T00:00"));
    CHECK(cli_run(&session, "search name"));
    CHECK(cli_run(&session, "tagged school"));
    CHECK(cli_run(&session, "conflicts"));
    CHECK(cli_run(&session, "count"));
    CHECK(cli_run(&session, "show 1"));
    CHECK(cli_run(&session, "help"));

    /* Blank lines and comments do nothing and are not errors. */
    CHECK(cli_run(&session, ""));
    CHECK(cli_run(&session, "    "));
    CHECK(cli_run(&session, "# just a note"));

    /* Bad commands report a problem instead of crashing. */
    CHECK(!cli_run(&session, "nonsense"));
    CHECK(!cli_run(&session, "add"));
    CHECK(!cli_run(&session, "add 2025-03-10T10:00 2025-03-10T09:00 Backwards"));
    CHECK(!cli_run(&session, "show 999"));
    CHECK(!cli_run(&session, "show abc"));
    CHECK(!cli_run(&session, "remove 999"));
    CHECK(!cli_run(&session, "tag 999 x"));
    CHECK(!cli_run(&session, "save"));
    CHECK(!cli_run(&session, "load"));

    CHECK(cli_run(&session, "save build/test-cli.txt"));
    CHECK(cli_run(&session, "clear"));
    CHECK(calendar_count(session.cal) == 0);

    /* load with no name reuses the file that was last saved. */
    CHECK(cli_run(&session, "load"));
    CHECK(calendar_count(session.cal) == 3);

    CHECK(cli_run(&session, "quit"));
    CHECK(session.quit);

    if (quiet != NULL) {
        fclose(quiet);
    }

    /* The load command replaces the calendar, so free the one in the session. */
    calendar_destroy(session.cal);
    remove("build/test-cli.txt");
}

int main(void)
{
    struct {
        const char *name;
        void (*run)(void);
    } tests[] = {
        { "leap years",            test_leap_years },
        { "valid times",           test_valid_times },
        { "reading times",         test_reading_times },
        { "comparing times",       test_comparing_times },
        { "making events",         test_making_events },
        { "tags",                  test_tags },
        { "overlapping",           test_overlapping },
        { "sorted order",          test_sorted_order },
        { "changing events",       test_changing_events },
        { "finding conflicts",     test_finding_conflicts },
        { "checking before adding", test_checking_before_adding },
        { "searching",             test_searching },
        { "saving and loading",    test_saving_and_loading },
        { "titles with punctuation", test_titles_with_punctuation },
        { "empty calendar file",   test_empty_calendar_file },
        { "bad files",             test_bad_files },
        { "bad id in file",        test_bad_id_in_file },
        { "long title",            test_long_title },
        { "commands",              test_commands },
    };

    int total = (int)(sizeof(tests) / sizeof(tests[0]));
    int failed = 0;

    for (int i = 0; i < total; i++) {
        test_name = tests[i].name;

        int before = checks_failed;
        tests[i].run();

        if (checks_failed > before) {
            failed++;
            printf("FAIL  %s\n", tests[i].name);
        } else {
            printf("ok    %s\n", tests[i].name);
        }
    }

    printf("\n%d of %d tests passed, %d of %d checks passed\n",
           total - failed, total, checks_done - checks_failed, checks_done);

    return failed == 0 ? 0 : 1;
}
