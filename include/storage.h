/*
 * Saving a calendar to a text file and reading it back.
 *
 * The file holds one block per event and looks like this:
 *
 *     # calendar v1
 *     EVENT
 *     id=3
 *     title=Team standup
 *     location=Zoom
 *     start=2025-03-10 09:00
 *     end=2025-03-10 09:30
 *     tags=work,standup
 *     END
 *
 * The location and tags lines are optional.
 */

#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "calendar.h"

/* A buffer of this size always holds an error message. */
#define STORAGE_ERROR_MAX 256

/*
 * Write the calendar to path, replacing whatever was there.
 * Returns false and puts a message in err if it fails. err may be NULL.
 */
bool storage_save(const Calendar *cal, const char *path,
                  char *err, size_t errlen);

/*
 * Read a calendar from path. The caller owns the result and must destroy it.
 * Returns NULL and puts a message in err if the file is missing or bad.
 * Because a new calendar is built, a bad file cannot damage an existing one.
 */
Calendar *storage_load(const char *path, char *err, size_t errlen);

#endif
