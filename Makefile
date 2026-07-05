CC ?= gcc

SRC_DIR    = src
INC_DIR    = include
BUILD_DIR  = build

# PREFIX defaults to /usr/local (the standard place for things NOT
# managed by the distro's package manager, e.g. pacman/apt). Override
# with `make install PREFIX=/usr` if you really want it in /usr/bin.
# DESTDIR is the usual staging-directory convention used by package
# builds (e.g. `make install DESTDIR=/tmp/pkgroot`) - it's prepended to
# everything but never baked into the binary itself.
PREFIX  ?= /usr/local
DESTDIR ?=
BINDIR   = $(DESTDIR)$(PREFIX)/bin

CFLAGS  += -I$(INC_DIR) -D_GNU_SOURCE -Wall -Wextra -std=c11 \
           $(shell pkg-config --cflags libpipewire-0.3)
LDLIBS  += $(shell pkg-config --libs libpipewire-0.3)

# -MMD: while compiling foo.c, also emit foo.d listing every header
#       foo.c actually #included (recursively), as a Make rule.
# -MP:  add a dummy phony target for each header, so deleting/renaming
#       a header doesn't make Make error out on a missing prerequisite.
DEPFLAGS = -MMD -MP

SRCS   = $(wildcard $(SRC_DIR)/*.c)
OBJS   = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS))
DEPS   = $(OBJS:.o=.d)
TARGET = pw_profile

.PHONY: all clean install uninstall

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDLIBS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Pull in the auto-generated per-file dependency lists so Make knows
# main.o depends on exactly the headers main.c includes, etc. - no
# manual header lists needed.
-include $(DEPS)

install: $(TARGET)
	install -d $(BINDIR)
	install -m 755 $(TARGET) $(BINDIR)/$(TARGET)

uninstall:
	rm -f $(BINDIR)/$(TARGET)

clean:
	rm -rf $(BUILD_DIR) $(TARGET)
