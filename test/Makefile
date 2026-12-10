CC = gcc
CFLAGS = -Wall -Wextra -Werror -I. -I./unity/src -g -DTEST_ENV \
         -fsanitize=address,undefined -fno-sanitize-recover=all \
         -fno-omit-frame-pointer
# One binary per platform: test_<platform>.c builds the app for it, runs the
# shared tests (shared_tests.c) and then its own.
PLATFORMS = emery flint gabbro
TARGETS = $(PLATFORMS:%=test_%)
COMMON_SRCS = pebble_mock.c unity/src/unity.c

# Hosts that build the app as one translation unit by #including src/c/*.c.
# Every such file must include every module, and the TU-include gate below
# checks each of them: a module missing from a host goes untested on that
# platform.
TU_HOSTS = $(TARGETS:%=%.c)
# Each of these registers the tests it defines.
TEST_FILES = shared_tests.c $(TU_HOSTS)

# State globals the reset-mirror lint must not find by name in
# reset_all_state(), each with its reason (none at present).
RESET_LINT_EXEMPT =

all: $(TARGETS)

.PHONY: all test clean

# The test files #include the app sources directly, so they are build inputs
# too.
test_%: test_%.c shared_tests.c $(COMMON_SRCS) $(wildcard ../src/c/*.c ../src/c/*.h) pebble.h
	$(CC) $(CFLAGS) -DTEST_$$(echo $* | tr a-z A-Z) $< $(COMMON_SRCS) -o $@

clean:
	rm -f $(TARGETS)

# Three guards before the binary runs: the registered-runner set (every defined
# test is registered, and the reverse),
# the TU-include gate, and the reset-mirror lint (every writable s_* state global defined
# at file scope in src/c must be restored by reset_all_state(), or it leaks
# between tests). The lint's name-grep can't see the three indirect mechanisms,
# so they resolve by hand: the wire-table sentinel walk (only the globals
# targeted by messaging.c's s_settings_fields),
# set_slots() (s_complication_slots), and reset_ui_snapshot() (s_shown_ui).
test: $(TARGETS)
	@for host in $(TEST_FILES); do \
	  defined=$$(mktemp); runner=$$(mktemp); \
	  sed -n 's/^void \(test_[a-zA-Z0-9_]*\)(void).*/\1/p' $$host | sort > $$defined; \
	  tr -d '\n' < $$host | grep -oE 'RUN_TEST\( *test_[a-zA-Z0-9_]*' \
	    | sed 's/RUN_TEST( *//' | sort > $$runner; \
	  drift=$$(comm -3 $$defined $$runner | sed 's/^\t/  registered but not defined: /; t; s/^/  defined but not registered: /'); \
	  rm -f $$defined $$runner; \
	  if [ -n "$$drift" ]; then echo "RUN_TEST drift in $$host:"; echo "$$drift"; exit 1; fi; \
	done
	@srcs=$$(ls ../src/c/*.c | sed 's#.*/##' | sort); \
	for host in $(TU_HOSTS); do \
	  incs=$$(sed -n 's|^#include "\.\./src/c/\([a-z_]*\.c\)".*|\1|p' $$host | sort); \
	  src_only=$$(printf '%s\n' "$$srcs" | grep -Fvx -- "$$incs" || true); \
	  inc_only=$$(printf '%s\n' "$$incs" | grep -Fvx -- "$$srcs" || true); \
	  if [ -n "$$src_only$$inc_only" ]; then \
	    echo "TU-include gate: src/c modules and $$host #includes differ"; \
	    for f in $$src_only; do echo "  only in src/c: $$f"; done; \
	    for f in $$inc_only; do echo "  only in $$host: $$f"; done; \
	    exit 1; \
	  fi; \
	done
	@body=$$(sed -n '/^static void reset_all_state(void) {/,/^}/p' shared_tests.c | sed 's|//.*||'); \
	if echo "$$body" | grep -q 'set_slots('; then body="$$body s_complication_slots"; fi; \
	if echo "$$body" | grep -q 'reset_ui_snapshot('; then body="$$body s_shown_ui"; fi; \
	wire=$$(sed -n '/^static const MessageField s_settings_fields\[\] = {/,/^};/p' ../src/c/messaging.c \
	    | grep -oE '&s_[a-z0-9_]+' | tr -d '&' | sort -u | tr '\n' ' '); \
	missing=""; \
	for name in $$(awk -f reset_lint.awk ../src/c/*.c | sort -u); do \
	  case " $$wire " in *" $$name "*) continue;; esac; \
	  case " $(RESET_LINT_EXEMPT) " in *" $$name "*) continue;; esac; \
	  echo "$$body" | grep -qw "$$name" || missing="$$missing $$name"; \
	done; \
	if [ -n "$$missing" ]; then \
	  echo "reset-mirror lint: state globals reset_all_state() does not restore:$$missing"; \
	  exit 1; \
	fi
	@set -e; for t in $(TARGETS); do ./$$t; done
