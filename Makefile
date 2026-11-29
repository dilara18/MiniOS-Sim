CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -pthread
LDFLAGS = -pthread -lm

SRC = src/main.c \
      src/common/process.c \
      src/common/input.c \
      src/common/simulation.c \
      src/sched/fcfs.c \
      src/sched/sjf.c \
      src/sched/srtf.c \
      src/sched/priority.c \
      src/sched/rr.c \
      src/sched/ready_queue.c \
      src/sched/lottery.c

TARGET = minios

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -Isrc $(SRC) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: all clean
