CC = gcc
CFLAGS = -Wall -Wextra -Werror -pthread
LDLIBS = -lmosquitto -lcjson -pthread

TARGET = main
SRC = main.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDLIBS)

clean:
	rm -f $(TARGET)