CC = gcc
CFLAGS = -Wall -Wextra -pthread -O2
# Include yolunu src/common olarak güncelledik
INCLUDES = -I./src/common

# utils.c dosyasının yolunu src/common/utils.c olarak düzelttik
SRCS = main.c src/common/utils.c src/producer.c src/consumer.c
OBJS = $(SRCS:.c=.o)
EXEC = os_project

all: $(EXEC)

$(EXEC): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS) $(EXEC)