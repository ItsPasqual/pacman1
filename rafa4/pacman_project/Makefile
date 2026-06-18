# ============================================================
#  PAC-MAN MVC — Makefile
# ============================================================
#  Compilar:
#    Linux/macOS:  make
#    Windows:      mingw32-make
#
#  Limpar:
#    make clean
# ============================================================

CC      = gcc
CFLAGS  = -Wall -Wextra -I.
LDFLAGS = -lm
TARGET  = pacman
SRC     = controller.c model.c view.c

ifeq ($(OS),Windows_NT)
    TARGET := pacman.exe
    RM = del /Q
else
    RM = rm -f
endif

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	$(RM) $(TARGET)

run: all
	./$(TARGET)

debug: $(SRC)
	$(CC) $(CFLAGS) -g -o $(TARGET) $^ $(LDFLAGS)

.PHONY: all clean run debug
