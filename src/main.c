/*
 * The program starts here.
 *
 *   calendar [-f FILE] [command ...]
 *
 * With commands on the command line it runs them and stops. With none it
 * reads commands typed by the user until they quit.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "calendar.h"
#include "cli.h"
#include "storage.h"

#define INPUT_MAX 512

/* True if the file can be opened for reading. */
static bool file_exists(const char *path)
{
    FILE *file = fopen(path, "r");

    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

static void print_usage(FILE *out, const char *program)
{
    fprintf(out,
            "usage: %s [-f FILE] [command ...]\n"
            "\n"
            "  -f FILE   Load FILE at the start and use it for save and load.\n"
            "            A file that does not exist yet is fine.\n"
            "  -h        Show this message.\n"
            "\n"
            "With no commands given, commands are read as they are typed.\n"
            "\n", program);
    cli_help(out);
}

/* Read and run commands until the user quits or the input ends. */
static void run_typed_commands(Session *session)
{
    char line[INPUT_MAX];

    printf("calendar. Type help for commands, quit to exit.\n");

    while (!session->quit) {
        printf("> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }
        cli_run(session, line);
    }
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    int next = 1;

    while (next < argc && argv[next][0] == '-') {
        if (strcmp(argv[next], "-h") == 0) {
            print_usage(stdout, argv[0]);
            return 0;
        }
        if (strcmp(argv[next], "-f") == 0) {
            if (next + 1 >= argc) {
                fprintf(stderr, "error: -f needs a file name\n");
                return 2;
            }
            path = argv[next + 1];
            next += 2;
            continue;
        }

        fprintf(stderr, "error: unknown option '%s'\n", argv[next]);
        return 2;
    }

    Calendar *empty = calendar_create();
    if (empty == NULL) {
        fprintf(stderr, "error: out of memory\n");
        return 1;
    }

    Session session;
    cli_start(&session, empty, path, stdout);

    if (path != NULL && file_exists(path)) {
        /*
         * The file is there, so it has to load. Carrying on with an empty
         * calendar would hide the problem, and the next save would write
         * over whatever the file still holds.
         */
        char message[STORAGE_ERROR_MAX];
        Calendar *loaded = storage_load(path, message, sizeof(message));

        if (loaded == NULL) {
            fprintf(stderr, "error: %s\n", message);
            calendar_destroy(session.cal);
            return 1;
        }

        calendar_destroy(session.cal);
        session.cal = loaded;
        fprintf(stderr, "loaded %d event(s) from %s\n",
                calendar_count(session.cal), path);
    }
    /* If the file is not there yet we just start empty, which is normal. */

    int status = 0;

    if (next < argc) {
        /* Each remaining argument is one command. */
        for (int i = next; i < argc && !session.quit; i++) {
            if (!cli_run(&session, argv[i])) {
                status = 1;
                break;
            }
        }
    } else {
        run_typed_commands(&session);
    }

    calendar_destroy(session.cal);
    return status;
}
