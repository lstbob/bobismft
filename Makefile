CC       = gcc
CFLAGS   = -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wpedantic -Werror -Wno-unused-result -Wformat=2 -Wshadow -Wvla -O2 -D_FORTIFY_SOURCE=2 -fstack-protector-strong -fPIE -MMD -MP $(EXTRA_CFLAGS)
LDFLAGS  = -pie -Wl,-z,relro,-z,now $(EXTRA_CFLAGS)
PREFIX  ?= $(HOME)/.local
TARGET   = ohbobismft

CORE_SRC  = $(wildcard core/src/*.c)
RENDER_SRC = $(wildcard renderer/src/*.c)
SRC       = main.c $(CORE_SRC) $(RENDER_SRC)
OBJ       = $(SRC:.c=.o)
INC       = -Icore/include -Irenderer/include

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

TEST_BINS = core/tests/test_meal_plan core/tests/test_date_utils core/tests/test_sanitize \
            core/tests/test_storage core/tests/test_editor core/tests/test_meal_plan_serialize \
            renderer/tests/test_grid renderer/tests/test_tui

clean:
	rm -f $(OBJ) $(OBJ:.o=.d) $(TARGET) $(TEST_BINS) core/tests/*.d renderer/tests/*.d

test: $(TARGET) $(TEST_BINS)
	@failed=0; \
	for t in $(TEST_BINS); do \
		echo "=== $$t ==="; \
		./$$t || failed=1; \
		echo; \
	done; \
	exit $$failed

core/tests/test_meal_plan: core/tests/test_meal_plan.c core/src/meal_plan.c core/src/sanitize.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

core/tests/test_date_utils: core/tests/test_date_utils.c core/src/date_utils.c core/src/meal_plan.c core/src/sanitize.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

core/tests/test_sanitize: core/tests/test_sanitize.c core/src/sanitize.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

core/tests/test_storage: core/tests/test_storage.c core/src/storage.c core/src/date_utils.c core/src/meal_plan.c core/src/input.c core/src/sanitize.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

core/tests/test_editor: core/tests/test_editor.c core/src/editor.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

core/tests/test_meal_plan_serialize: core/tests/test_meal_plan_serialize.c core/src/meal_plan.c core/src/sanitize.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

renderer/tests/test_grid: renderer/tests/test_grid.c renderer/src/grid.c renderer/src/tui.c core/src/meal_plan.c core/src/date_utils.c core/src/sanitize.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

renderer/tests/test_tui: renderer/tests/test_tui.c renderer/src/tui.c
	$(CC) $(CFLAGS) $(INC) -o $@ $^ $(LDFLAGS)

test-asan:
	$(MAKE) clean && $(MAKE) test EXTRA_CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
	$(MAKE) clean

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

-include $(OBJ:.o=.d)

.PHONY: all clean test test-asan install uninstall
