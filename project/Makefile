CC ?= gcc
CFLAGS = -std=c17 -Wall -Wextra -O2 -Iinclude -Ithird_party/cjson -Ithird_party/mongoose
LDFLAGS = -lws2_32

SRC = \
	src/models.c \
	src/geo.c \
	src/rules.c \
	src/fusion.c \
	src/ops.c \
	src/json_io.c \
	src/alert_bus.c \
	src/scenario.c \
	src/http_server.c \
	src/main.c \
	third_party/cjson/cJSON.c \
	third_party/mongoose/mongoose.c

TEST_SRC = \
	tests/test_geo.c \
	tests/test_rules.c \
	src/models.c \
	src/geo.c \
	src/rules.c \
	src/fusion.c \
	src/ops.c \
	third_party/cjson/cJSON.c

.PHONY: all clean test

all: build/anchor-server.exe

build:
	mkdir -p build

build/anchor-server.exe: $(SRC) | build
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS)

build/anchor-tests.exe: $(TEST_SRC) | build
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC) -lm

test: build/anchor-tests.exe
	./build/anchor-tests.exe

clean:
	rm -f build/anchor-server.exe build/anchor-tests.exe
