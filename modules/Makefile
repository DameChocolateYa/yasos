
TARGET = libys.so

CC = gcc
AS = gcc
YS = yasos

CFLAGS = -Wall -Wextra -O0 -fPIC -g -fvisibility=hidden
ASFLAGS = -fPIC
LDFLAGS = -shared
LDLIBS = -L/usr/lib/yslib -lys

SRC_C        = $(wildcard *.c)
SRC_S_MANUAL = $(filter-out $(SRC_YS:.ys=.s), $(wildcard *.s))
SRC_YS       = $(wildcard *.ys)
SRC_S_GEN    = $(SRC_YS:.ys=.s)

OBJ_C        = $(SRC_C:.c=.o)
OBJ_S_MANUAL = $(SRC_S_MANUAL:.s=.o)
OBJ_YS       = $(SRC_YS:.ys=.o)

OBJ = $(OBJ_C) $(OBJ_S_MANUAL) $(OBJ_YS)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(AS) $(ASFLAGS) -c $< -o $@

%.s: %.ys
	$(YS) -S $<

%.o: %.ys
	$(YS) -S $<
	$(AS) $(ASFLAGS) -c $*.s -o $@

clean:
	rm -f $(OBJ) $(TARGET) $(SRC_S_GEN)

distclean: clean

install:
	mkdir -p /usr/include/ysinclude
	mkdir -p /usr/lib/yslib
	cp -fr modules/libys.so /usr/lib/yslib
	cp -fr modules/headers/*.ys /usr/include/ysinclude

.PHONY: all clean distclean install
