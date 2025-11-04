CC      ?= clang
CFLAGS  ?= -std=c17 -Wall -Wextra -pedantic -Iinclude
LDFLAGS ?=

SRC_DIR := src
OBJ_DIR := build

# find all .c files recursively in src/
SOURCES := $(shell find $(SRC_DIR) -type f -name '*.c')
OBJECTS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SOURCES))

.PHONY: all clean

all: main

main: $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^

# compile each .c to a mirrored path under build/
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR)/* main
