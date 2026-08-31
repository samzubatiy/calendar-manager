/* Reading and running the commands the user types. */

#ifndef CLI_H
#define CLI_H

#include <stdbool.h>
#include <stdio.h>

#include "calendar.h"

typedef struct {
    /*
     * The session owns this calendar. The load command frees it and puts a
     * new one here, so do not keep a separate pointer to it.
     */
    Calendar *cal;
    char path[256];   /* File used by save and load when given no name. */
    bool quit;        /* Set by the quit command. */
    FILE *out;        /* Where messages are printed. */
} Session;

/* Set up a session. path may be NULL. */
void cli_start(Session *session, Calendar *cal, const char *path, FILE *out);

/*
 * Run one line. Returns true if it worked.
 * A blank line or a line starting with # does nothing and counts as working.
 */
bool cli_run(Session *session, const char *line);

/* Print the list of commands. */
void cli_help(FILE *out);

#endif
