# calendar-manager

CC      ?= cc
CSTD    ?= -std=c11
WARN     = -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes \
           -Wmissing-prototypes
OPT     ?= -O2
CFLAGS  ?= $(CSTD) $(WARN) $(OPT) -Iinclude
LDFLAGS ?=

BUILD    = build
BIN      = $(BUILD)/calendar
TEST_BIN = $(BUILD)/run_tests

LIB_SRC  = src/datetime.c src/event.c src/calendar.c src/storage.c src/cli.c
APP_SRC  = $(LIB_SRC) src/main.c
TEST_SRC = $(LIB_SRC) tests/test_main.c

LIB_OBJ  = $(LIB_SRC:%.c=$(BUILD)/%.o)
APP_OBJ  = $(APP_SRC:%.c=$(BUILD)/%.o)
TEST_OBJ = $(TEST_SRC:%.c=$(BUILD)/%.o)

.PHONY: all test check clean run sanitize format-check help

all: $(BIN)

$(BIN): $(APP_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_BIN): $(TEST_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# Run the unit tests.
test: $(TEST_BIN)
	@./$(TEST_BIN)

# Build and test with the address and undefined-behaviour sanitizers on.
# The instrumented objects go in their own directory so that they can never be
# linked into the ordinary build, which would fail for want of the runtime.
SAN_FLAGS = -fsanitize=address,undefined
sanitize:
	@$(MAKE) --no-print-directory test \
		BUILD=$(BUILD)/sanitize \
		OPT="-O1 -g $(SAN_FLAGS) -fno-omit-frame-pointer" \
		LDFLAGS="$(SAN_FLAGS)"

# What CI runs.
check: test sanitize

run: $(BIN)
	@./$(BIN)

clean:
	@rm -rf $(BUILD)

help:
	@echo "make            Build $(BIN)"
	@echo "make test       Build and run the unit tests"
	@echo "make sanitize   Re-run the tests under ASan and UBSan"
	@echo "make check      test + sanitize"
	@echo "make run        Build and start an interactive session"
	@echo "make clean      Remove the build directory"

-include $(APP_OBJ:.o=.d) $(TEST_OBJ:.o=.d)
