# Saucer Season - build system.
#
#   make          optimized build
#   make server   score server for the online leaderboard
#   make web      WebAssembly build for browsers (needs emscripten)
#   make debug    AddressSanitizer + UndefinedBehaviorSanitizer build
#   make format   reformat every source file with clang-format
#   make check    verify the coding style (see README.md)
#   make clean    remove build products

NAME     := saucer-season
CC       ?= cc
SRC      := $(wildcard src/*.c)
HEADERS  := $(wildcard src/*.h)

WARNINGS := -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes \
            -Wmissing-prototypes -Wold-style-definition -Wvla \
            -Wcast-qual -Wwrite-strings -Wundef -Werror
OPT      ?= -O2
CFLAGS   := -std=c11 $(OPT) $(WARNINGS) -MMD -MP
LDLIBS   := -lcsfml-graphics -lcsfml-window -lcsfml-audio -lcsfml-network \
            -lcsfml-system -lssl -lcrypto -lm

BUILD    := build/release
OBJ      := $(SRC:src/%.c=$(BUILD)/%.o)

SERVER      := saucer-scores
SERVER_SRC  := server/main.c src/link.c src/websocket.c src/tls.c \
               src/netbuf.c src/scores.c
SERVER_LIBS := -lcsfml-network -lcsfml-system -lssl -lcrypto

WEB_DIR     := build/web
WEB_SRC     := $(filter-out src/tls.c,$(SRC)) $(wildcard web/*.c)
WEB_HEADERS := $(HEADERS) $(wildcard web/*.h web/SFML/*.h)
WEB_FLAGS   := -std=gnu11 -O2 $(WARNINGS) -Iweb -sALLOW_MEMORY_GROWTH=1 \
               -sINITIAL_MEMORY=67108864 -sMIN_WEBGL_VERSION=1 \
               -lwebsocket.js -lopenal -lidbfs.js

all: $(NAME)

web: $(WEB_DIR)/saucer-season.js $(WEB_DIR)/index.html

$(WEB_DIR)/saucer-season.js: $(WEB_SRC) $(WEB_HEADERS)
	@mkdir -p $(WEB_DIR)
	emcc $(WEB_FLAGS) -o $@ $(WEB_SRC)

$(WEB_DIR)/index.html: web/shell.html
	@mkdir -p $(WEB_DIR)
	cp $< $@

server: $(SERVER)

$(SERVER): $(SERVER_SRC) $(HEADERS)
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) $(LDFLAGS) -o $@ $(SERVER_SRC) \
	    $(SERVER_LIBS)

$(NAME): $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

debug:
	$(MAKE) NAME=$(NAME)-debug BUILD=build/debug \
	    OPT="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined" \
	    LDFLAGS="-fsanitize=address,undefined"
	$(MAKE) server SERVER=$(SERVER)-debug \
	    OPT="-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined" \
	    LDFLAGS="-fsanitize=address,undefined"

format:
	clang-format -i $(SRC) $(HEADERS) server/main.c $(wildcard web/*.c) \
	    $(wildcard web/*.h web/SFML/*.h)

check:
	./scripts/check_style.sh

clean:
	$(RM) -r build $(NAME) $(NAME)-debug $(SERVER) $(SERVER)-debug

-include $(OBJ:.o=.d)

.PHONY: all server web debug format check clean
