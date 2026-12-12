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
TEST_TARGET = tests/test_input

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -Isrc $(SRC) -o $(TARGET) $(LDFLAGS)

$(TEST_TARGET): tests/test_input.c src/common/input.c src/common/input.h src/common/process.h
	$(CC) $(CFLAGS) -Isrc tests/test_input.c src/common/input.c -o $(TEST_TARGET) $(LDFLAGS)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -f $(TARGET) $(TEST_TARGET) tests/.input_test_tmp.txt

.PHONY: all test clean
