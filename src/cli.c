#include "cli.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "storage.h"

#define MAX_WORDS 24
#define WORD_MAX 128

/* How many events a single search will show. */
#define MAX_RESULTS 128

/* One command line split into words. */
typedef struct {
    char word[MAX_WORDS][WORD_MAX];
    int count;
    bool truncated;   /* True if the line had more words than would fit. */
} Words;

/* Split a line on spaces. */
static void split_words(const char *line, Words *out)
{
    out->count = 0;
    out->truncated = false;

    while (*line != '\0' && out->count < MAX_WORDS) {
        while (isspace((unsigned char)*line)) {
            line++;
        }
        if (*line == '\0') {
            break;
        }

        int length = 0;
        char *word = out->word[out->count];

        while (*line != '\0' && !isspace((unsigned char)*line)) {
            if (length < WORD_MAX - 1) {
                word[length] = *line;
                length++;
            }
            line++;
        }

        word[length] = '\0';
        out->count++;
    }

    /* Anything left over did not fit, and the caller should say so. */
    while (isspace((unsigned char)*line)) {
        line++;
    }
    if (*line != '\0') {
        out->truncated = true;
    }
}

/*
 * Join the words from index onward into one string separated by spaces.
 * Returns false if they did not all fit, so the caller can warn about it.
 */
static bool join_words(const Words *words, int index, char *out, size_t size)
{
    size_t used = 0;

    out[0] = '\0';

    for (int i = index; i < words->count; i++) {
        int written = snprintf(out + used, size - used, "%s%s",
                               i > index ? " " : "", words->word[i]);

        if (written < 0 || (size_t)written >= size - used) {
            return false;
        }
        used += (size_t)written;
    }
    return !words->truncated;
}

/* Read a whole number. Returns false if the word is not a number. */
static bool read_number(const char *word, long *out)
{
    char *stop = NULL;
    long value = strtol(word, &stop, 10);

    if (stop == word || *stop != '\0') {
        return false;
    }
    *out = value;
    return true;
}

/*
 * Read a time starting at word *index. It can be written as one word,
 * "2025-03-10T09:00", or as two, "2025-03-10 09:00". Moves *index past it.
 */
static bool read_time(const Words *words, int *index, DateTime *out)
{
    if (*index >= words->count) {
        return false;
    }

    if (dt_parse(words->word[*index], out)) {
        *index += 1;
        return true;
    }

    if (*index + 1 < words->count) {
        char both[WORD_MAX * 2];
        snprintf(both, sizeof(both), "%s %s",
                 words->word[*index], words->word[*index + 1]);

        if (dt_parse(both, out)) {
            *index += 2;
            return true;
        }
    }
    return false;
}

/* Print one line describing an event. */
static void print_event(FILE *out, const Event *event)
{
    char start_text[DT_STRING_LEN];
    char end_text[DT_STRING_LEN];

    dt_format(event->start, start_text, sizeof(start_text));

    /* If the event ends on the same day, show only the end time. */
    if (dt_same_day(event->start, event->end)) {
        snprintf(end_text, sizeof(end_text), "%02d:%02d",
                 event->end.hour, event->end.minute);
    } else {
        dt_format(event->end, end_text, sizeof(end_text));
    }

    fprintf(out, "  #%-3d %s - %s  %s", event->id, start_text, end_text,
            event->title);

    if (event->location[0] != '\0') {
        fprintf(out, "  @%s", event->location);
    }

    if (event->tag_count > 0) {
        fprintf(out, "  [%s", event->tags[0]);
        for (int i = 1; i < event->tag_count; i++) {
            fprintf(out, ",%s", event->tags[i]);
        }
        fprintf(out, "]");
    }

    fprintf(out, "\n");
}

/* Print a list of events, or a message when there are none. */
static void print_events(FILE *out, Event **events, int count,
                         const char *when_empty)
{
    if (count == 0) {
        fprintf(out, "%s\n", when_empty);
        return;
    }

    for (int i = 0; i < count; i++) {
        print_event(out, events[i]);
    }

    if (count == MAX_RESULTS) {
        fprintf(out, "  (only the first %d are shown)\n", MAX_RESULTS);
    }
}

/* Print an error and return false, which is what the commands report. */
static bool problem(Session *session, const char *message)
{
    fprintf(session->out, "error: %s\n", message);
    return false;
}

void cli_start(Session *session, Calendar *cal, const char *path, FILE *out)
{
    memset(session, 0, sizeof(Session));
    session->cal = cal;
    session->out = out;
    if (out == NULL) {
        session->out = stdout;
    }
    if (path != NULL) {
        snprintf(session->path, sizeof(session->path), "%s", path);
    }
}

void cli_help(FILE *out)
{
    fprintf(out,
        "Times are written YYYY-MM-DD HH:MM, or YYYY-MM-DDTHH:MM as one word.\n"
        "\n"
        "  add <start> <end> <title>   Add an event\n"
        "  list                        List every event\n"
        "  between <start> <end>       List events in a period\n"
        "  show <id>                   Show one event\n"
        "  remove <id>                 Delete an event\n"
        "  retitle <id> <title>        Rename an event\n"
        "  where <id> <location>       Set an event's location\n"
        "  move <id> <start> <end>     Give an event new times\n"
        "  tag <id> <tag>              Add a tag\n"
        "  untag <id> <tag>            Remove a tag\n"
        "  search <text>               Find events by title\n"
        "  tagged <tag>                Find events by tag\n"
        "  conflicts                   Show events that overlap\n"
        "  count                       How many events there are\n"
        "  save [<file>]               Save the calendar\n"
        "  load [<file>]               Load a calendar\n"
        "  clear                       Delete every event\n"
        "  help                        Show this list\n"
        "  quit                        Exit\n");
}

static bool do_add(Session *session, const Words *words)
{
    int index = 1;
    DateTime start;
    DateTime end;

    if (!read_time(words, &index, &start)) {
        return problem(session, "add: could not read the start time");
    }
    if (!read_time(words, &index, &end)) {
        return problem(session, "add: could not read the end time");
    }
    if (index >= words->count) {
        return problem(session, "add: a title is needed");
    }

    char title[EVENT_TITLE_MAX];
    bool whole_title = join_words(words, index, title, sizeof(title));

    Event *event = event_create(title, NULL, start, end);
    if (event == NULL) {
        return problem(session, "add: the end must come after the start");
    }

    /* Warn about overlaps, but still add the event. Double booking is allowed. */
    Event *clashes[MAX_RESULTS];
    int clash_count = calendar_conflicts_with(session->cal, event, clashes,
                                              MAX_RESULTS);

    int id = calendar_add(session->cal, event);
    if (id < 0) {
        event_destroy(event);
        return problem(session, "add: the event could not be added");
    }

    fprintf(session->out, "added #%d\n", id);

    if (!whole_title) {
        fprintf(session->out, "note: the title was too long and was shortened\n");
    }

    if (clash_count > 0) {
        fprintf(session->out, "warning: this overlaps %d other event%s\n",
                clash_count, clash_count == 1 ? "" : "s");
        print_events(session->out, clashes, clash_count, "");
    }
    return true;
}

static bool do_list(Session *session)
{
    Event *results[MAX_RESULTS];
    int count = calendar_list(session->cal, results, MAX_RESULTS);

    print_events(session->out, results, count, "the calendar is empty");
    return true;
}

static bool do_between(Session *session, const Words *words)
{
    int index = 1;
    DateTime start;
    DateTime end;

    if (!read_time(words, &index, &start) || !read_time(words, &index, &end)) {
        return problem(session, "between: two times are needed");
    }

    Event *results[MAX_RESULTS];
    int count = calendar_search_between(session->cal, start, end, results,
                                        MAX_RESULTS);

    print_events(session->out, results, count, "no events in that period");
    return true;
}

static bool do_show(Session *session, const Words *words)
{
    long id;

    if (words->count < 2 || !read_number(words->word[1], &id)) {
        return problem(session, "show: an event id is needed");
    }

    const Event *event = calendar_find(session->cal, (int)id);
    if (event == NULL) {
        return problem(session, "show: no event has that id");
    }

    char start_text[DT_STRING_LEN];
    char end_text[DT_STRING_LEN];

    fprintf(session->out, "#%d  %s\n", event->id, event->title);
    fprintf(session->out, "  start    %s\n",
            dt_format(event->start, start_text, sizeof(start_text)));
    fprintf(session->out, "  end      %s\n",
            dt_format(event->end, end_text, sizeof(end_text)));
    fprintf(session->out, "  length   %ld minutes\n", event_duration(event));

    if (event->location[0] != '\0') {
        fprintf(session->out, "  location %s\n", event->location);
    }

    if (event->tag_count > 0) {
        fprintf(session->out, "  tags     %s", event->tags[0]);
        for (int i = 1; i < event->tag_count; i++) {
            fprintf(session->out, ", %s", event->tags[i]);
        }
        fprintf(session->out, "\n");
    }
    return true;
}

static bool do_remove(Session *session, const Words *words)
{
    long id;

    if (words->count < 2 || !read_number(words->word[1], &id)) {
        return problem(session, "remove: an event id is needed");
    }
    if (!calendar_remove(session->cal, (int)id)) {
        return problem(session, "remove: no event has that id");
    }

    fprintf(session->out, "removed #%ld\n", id);
    return true;
}

static bool do_retitle(Session *session, const Words *words)
{
    long id;

    if (words->count < 3 || !read_number(words->word[1], &id)) {
        return problem(session, "retitle: an id and a title are needed");
    }

    Event *event = calendar_find(session->cal, (int)id);
    if (event == NULL) {
        return problem(session, "retitle: no event has that id");
    }

    char title[EVENT_TITLE_MAX];
    bool whole_title = join_words(words, 2, title, sizeof(title));

    if (!event_set_title(event, title)) {
        return problem(session, "retitle: the title cannot be empty");
    }

    fprintf(session->out, "renamed #%ld\n", id);
    if (!whole_title) {
        fprintf(session->out, "note: the title was too long and was shortened\n");
    }
    return true;
}

static bool do_where(Session *session, const Words *words)
{
    long id;

    if (words->count < 3 || !read_number(words->word[1], &id)) {
        return problem(session, "where: an id and a location are needed");
    }

    Event *event = calendar_find(session->cal, (int)id);
    if (event == NULL) {
        return problem(session, "where: no event has that id");
    }

    char location[EVENT_LOCATION_MAX];
    bool whole_location = join_words(words, 2, location, sizeof(location));
    event_set_location(event, location);

    fprintf(session->out, "updated #%ld\n", id);
    if (!whole_location) {
        fprintf(session->out,
                "note: the location was too long and was shortened\n");
    }
    return true;
}

static bool do_move(Session *session, const Words *words)
{
    long id;

    if (words->count < 3 || !read_number(words->word[1], &id)) {
        return problem(session, "move: an id, a start and an end are needed");
    }

    int index = 2;
    DateTime start;
    DateTime end;

    if (!read_time(words, &index, &start) || !read_time(words, &index, &end)) {
        return problem(session, "move: could not read the new times");
    }
    if (!calendar_reschedule(session->cal, (int)id, start, end)) {
        return problem(session,
                       "move: no event has that id, or the end is not after "
                       "the start");
    }

    fprintf(session->out, "moved #%ld\n", id);
    return true;
}

static bool do_tag(Session *session, const Words *words, bool adding)
{
    long id;

    if (words->count < 3 || !read_number(words->word[1], &id)) {
        return problem(session, "tag: an id and a tag are needed");
    }

    Event *event = calendar_find(session->cal, (int)id);
    if (event == NULL) {
        return problem(session, "tag: no event has that id");
    }

    if (adding) {
        if (!event_add_tag(event, words->word[2])) {
            return problem(session,
                           "tag: the tag is already there or there is no room");
        }
        fprintf(session->out, "tagged #%ld\n", id);
    } else {
        if (!event_remove_tag(event, words->word[2])) {
            return problem(session, "untag: the event does not have that tag");
        }
        fprintf(session->out, "untagged #%ld\n", id);
    }
    return true;
}

static bool do_search(Session *session, const Words *words, bool by_tag)
{
    if (words->count < 2) {
        return problem(session, "search: some text is needed");
    }

    Event *results[MAX_RESULTS];
    int count;

    if (by_tag) {
        count = calendar_search_tag(session->cal, words->word[1], results,
                                    MAX_RESULTS);
    } else {
        char text[WORD_MAX];
        join_words(words, 1, text, sizeof(text));
        count = calendar_search_title(session->cal, text, results, MAX_RESULTS);
    }

    print_events(session->out, results, count, "nothing matched");
    return true;
}

static bool do_conflicts(Session *session)
{
    Conflict results[MAX_RESULTS];
    int count = calendar_find_conflicts(session->cal, results, MAX_RESULTS);

    if (count == 0) {
        fprintf(session->out, "no conflicts\n");
        return true;
    }

    fprintf(session->out, "%d conflict%s\n", count, count == 1 ? "" : "s");
    for (int i = 0; i < count; i++) {
        print_event(session->out, results[i].a);
        print_event(session->out, results[i].b);
        fprintf(session->out, "\n");
    }
    return true;
}

static bool do_save(Session *session, const Words *words)
{
    char path[sizeof(session->path)];

    if (words->count > 1) {
        snprintf(path, sizeof(path), "%s", words->word[1]);
    } else if (session->path[0] != '\0') {
        snprintf(path, sizeof(path), "%s", session->path);
    } else {
        return problem(session, "save: no file name has been given");
    }

    char message[STORAGE_ERROR_MAX];
    if (!storage_save(session->cal, path, message, sizeof(message))) {
        return problem(session, message);
    }

    snprintf(session->path, sizeof(session->path), "%s", path);
    fprintf(session->out, "saved %d event(s) to %s\n",
            calendar_count(session->cal), path);
    return true;
}

static bool do_load(Session *session, const Words *words)
{
    char path[sizeof(session->path)];

    if (words->count > 1) {
        snprintf(path, sizeof(path), "%s", words->word[1]);
    } else if (session->path[0] != '\0') {
        snprintf(path, sizeof(path), "%s", session->path);
    } else {
        return problem(session, "load: no file name has been given");
    }

    char message[STORAGE_ERROR_MAX];
    Calendar *loaded = storage_load(path, message, sizeof(message));
    if (loaded == NULL) {
        return problem(session, message);
    }

    /* Only swap in the new calendar once the file has been read successfully. */
    calendar_destroy(session->cal);
    session->cal = loaded;

    snprintf(session->path, sizeof(session->path), "%s", path);
    fprintf(session->out, "loaded %d event(s) from %s\n",
            calendar_count(session->cal), path);
    return true;
}

bool cli_run(Session *session, const char *line)
{
    if (session == NULL || line == NULL) {
        return false;
    }

    Words words;
    split_words(line, &words);

    if (words.count == 0 || words.word[0][0] == '#') {
        return true;
    }

    const char *command = words.word[0];

    if (strcmp(command, "add") == 0) {
        return do_add(session, &words);
    }
    if (strcmp(command, "list") == 0) {
        return do_list(session);
    }
    if (strcmp(command, "between") == 0) {
        return do_between(session, &words);
    }
    if (strcmp(command, "show") == 0) {
        return do_show(session, &words);
    }
    if (strcmp(command, "remove") == 0) {
        return do_remove(session, &words);
    }
    if (strcmp(command, "retitle") == 0) {
        return do_retitle(session, &words);
    }
    if (strcmp(command, "where") == 0) {
        return do_where(session, &words);
    }
    if (strcmp(command, "move") == 0) {
        return do_move(session, &words);
    }
    if (strcmp(command, "tag") == 0) {
        return do_tag(session, &words, true);
    }
    if (strcmp(command, "untag") == 0) {
        return do_tag(session, &words, false);
    }
    if (strcmp(command, "search") == 0) {
        return do_search(session, &words, false);
    }
    if (strcmp(command, "tagged") == 0) {
        return do_search(session, &words, true);
    }
    if (strcmp(command, "conflicts") == 0) {
        return do_conflicts(session);
    }
    if (strcmp(command, "save") == 0) {
        return do_save(session, &words);
    }
    if (strcmp(command, "load") == 0) {
        return do_load(session, &words);
    }
    if (strcmp(command, "count") == 0) {
        fprintf(session->out, "%d\n", calendar_count(session->cal));
        return true;
    }
    if (strcmp(command, "clear") == 0) {
        calendar_clear(session->cal);
        fprintf(session->out, "cleared\n");
        return true;
    }
    if (strcmp(command, "help") == 0) {
        cli_help(session->out);
        return true;
    }
    if (strcmp(command, "quit") == 0 || strcmp(command, "exit") == 0) {
        session->quit = true;
        return true;
    }

    fprintf(session->out, "error: unknown command '%s'. Type help.\n", command);
    return false;
}
