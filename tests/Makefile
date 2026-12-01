# filepath: /home/mateusz/repos/yasvi/tests/Makefile

CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -I. -I..
LDFLAGS =

ifeq ($(CC), gcc)
CFLAGS += -fsanitize=address
LDFLAGS += -fsanitize=address
endif

# System Under Test sources (will be compiled with tests)
SUT_SRCS = ../autosave.c ../buffer.c ../config.c ../fileops.c ../indent.c ../record.c ../termpanel.c ../buffer_row.c ../command.c ../completion.c ../pathcomplete.c ../help.c ../search.c ../tags.c \
           ../make.c ../man.c ../run.c \
           ../filetypes/filetype.c ../filetypes/c.c ../filetypes/shell.c \
           ../filetypes/zig.c ../filetypes/pio.c ../filetypes/conf.c \
           ../filetypes/makefile.c

# File manager sources (need ncurses)
FM_SRCS = ../file_manager.c

# Toolbar sources (needed for editor tests)
TOOLBAR_SRCS = ../toolbar.c ../toolbar_widget.c ../toolbar_widgets.c

# Mock sources for editor tests
MOCK_SRCS = mock_ncurses.c

# Test sources
TEST_NAMES = buffer_tests command_tests \
             buffer_row_character_tests \
             buffer_row_string_tests \
             buffer_row_navigation_tests \
             buffer_row_line_tests \
             buffer_row_highlight_tests \
             zig_highlight_tests \
             pio_highlight_tests \
             conf_highlight_tests \
             make_highlight_tests \
             yasc_highlight_tests \
             completion_tests \
             buffer_lifecycle_tests \
             buffer_row_management_tests \
             buffer_navigation_tests \
             buffer_line_ops_tests \
             buffer_file_tests \
             editor_state_tests \
             editor_command_tests \
             editor_key_tests \
             file_manager_unit_tests \
             file_manager_integration_tests \
             buffer_tab_integration_tests \
             search_tests \
             tags_tests \
             pathcomplete_tests \
             search_cycle_tests \
             toolbar_layout_tests \
             autosave_tests \
             man_tests \
             make_tests \
             record_tests \
             shell_command_tests \
             termpanel_tests \
             file_ops_tests \
             indent_tests

TEST_BINS = $(patsubst %,build/%,$(TEST_NAMES))

all: $(TEST_BINS) run

build:
	mkdir -p build

# Pattern rule for test executables - compile SUT sources with each test
build/buffer_tests: buffer_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_tests.c $(SUT_SRCS) $(LDFLAGS)

build/command_tests: command_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ command_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_row_character_tests: buffer_row_character_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_row_character_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_row_string_tests: buffer_row_string_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_row_string_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_row_navigation_tests: buffer_row_navigation_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_row_navigation_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_row_line_tests: buffer_row_line_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_row_line_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_row_highlight_tests: buffer_row_highlight_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_row_highlight_tests.c $(SUT_SRCS) $(LDFLAGS)

build/zig_highlight_tests: zig_highlight_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ zig_highlight_tests.c $(SUT_SRCS) $(LDFLAGS)

build/pio_highlight_tests: pio_highlight_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ pio_highlight_tests.c $(SUT_SRCS) $(LDFLAGS)

build/conf_highlight_tests: conf_highlight_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ conf_highlight_tests.c $(SUT_SRCS) $(LDFLAGS)

build/make_highlight_tests: make_highlight_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ make_highlight_tests.c $(SUT_SRCS) $(LDFLAGS)

build/yasc_highlight_tests: yasc_highlight_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ yasc_highlight_tests.c $(SUT_SRCS) $(LDFLAGS)

build/completion_tests: completion_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ completion_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_lifecycle_tests: buffer_lifecycle_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_lifecycle_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_row_management_tests: buffer_row_management_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_row_management_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_navigation_tests: buffer_navigation_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_navigation_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_line_ops_tests: buffer_line_ops_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_line_ops_tests.c $(SUT_SRCS) $(LDFLAGS)

build/buffer_file_tests: buffer_file_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ buffer_file_tests.c $(SUT_SRCS) $(LDFLAGS)

# Editor tests use a special build that compiles editor.c with mock ncurses
# We use -include to force mock_ncurses.h to be included first, and -D to prevent real ncurses
EDITOR_TEST_CFLAGS = $(CFLAGS) -include mock_ncurses.h -D__NCURSES_H \
                     -DYASVI_SYSTEM_TAGS='"/tmp/yasvi_libc_test.tags"' \
                     -DYASVI_INCLUDE_PATH='"/tmp/yasvi_include_test"'

build/editor_state_tests: editor_state_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ editor_state_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/editor_command_tests: editor_command_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ editor_command_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/editor_key_tests: editor_key_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ editor_key_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

# The mock, like the editor tests: with plain CFLAGS, -I. made file_manager.c's
# <ncurses.h> the empty tests/ncurses.h shim, so nothing ncurses was declared.
build/file_manager_unit_tests: file_manager_unit_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(FM_SRCS) acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ file_manager_unit_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(FM_SRCS) $(LDFLAGS)

build/file_manager_integration_tests: file_manager_integration_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ file_manager_integration_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/buffer_tab_integration_tests: buffer_tab_integration_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ buffer_tab_integration_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/search_tests: search_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ search_tests.c $(SUT_SRCS) $(LDFLAGS)

build/tags_tests: tags_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ tags_tests.c $(SUT_SRCS) $(LDFLAGS)

build/pathcomplete_tests: pathcomplete_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ pathcomplete_tests.c $(SUT_SRCS) $(LDFLAGS)

build/search_cycle_tests: search_cycle_tests.c $(SUT_SRCS) acutest.h | build
	$(CC) $(CFLAGS) -o $@ search_cycle_tests.c $(SUT_SRCS) $(LDFLAGS)

build/toolbar_layout_tests: toolbar_layout_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ toolbar_layout_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/autosave_tests: autosave_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ autosave_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/man_tests: man_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) -o $@ man_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

# :make's log and session go to the build directory, not the real /tmp ones.
MAKE_TEST_PATHS = -DMAKE_LOG_PATH='"build/yasvi-make-test.log"' \
                  -DMAKE_SESSION_PATH='"build/yasvi-session-test"'

build/make_tests: make_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) $(MAKE_TEST_PATHS) -o $@ make_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/record_tests: record_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) $(MAKE_TEST_PATHS) -o $@ record_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/shell_command_tests: shell_command_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) $(MAKE_TEST_PATHS) -DRUN_OUTPUT_PATH='"build/yasvi-cmd-test.out"' -o $@ shell_command_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/file_ops_tests: file_ops_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) $(MAKE_TEST_PATHS) -o $@ file_ops_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/indent_tests: indent_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) $(MAKE_TEST_PATHS) -o $@ indent_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

build/termpanel_tests: termpanel_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c acutest.h mock_ncurses.h | build
	$(CC) $(EDITOR_TEST_CFLAGS) $(MAKE_TEST_PATHS) -o $@ termpanel_tests.c $(SUT_SRCS) $(MOCK_SRCS) $(TOOLBAR_SRCS) $(FM_SRCS) ../editor.c ../window.c $(LDFLAGS)

run: $(TEST_BINS)
	@for test in $(TEST_NAMES); do \
		echo "Running build/$$test..."; \
		./build/$$test || exit 1; \
	done

clean:
	rm -rf build

.PHONY: all clean run
