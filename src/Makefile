SRCS:=$(wildcard *.c)
OBJS:=$(patsubst %.c,%.o,$(SRCS))
ELF:=process_pool_server
cc:=gcc
CFLAGS:=-g -I /usr/include/mysql
$(ELF):$(OBJS)
	gcc $^ -o $@ -g -lpthread -lmysqlclient
.PHONY:clean
clean:
	rm -rf $(ELF) $(OBJS)
