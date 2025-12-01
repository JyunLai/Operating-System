CC = riscv64-linux-gnu-gcc
CFLAGS = -Wall -Wextra -O2 -pedantic -pthread -static

TARGET = sched_demo_314553031
SOURCE = $(TARGET).c

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CC) $(CFLAGS) $(SOURCE) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean