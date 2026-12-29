CC = gcc
TARGETS = server client
LIBS = -lsocket -lnsl

all: $(TARGETS)

server: server_async.c
	$(CC) server_async.c -o server $(LIBS)

client: client.c
	$(CC) client.c -o client $(LIBS)

clean:
	rm -f $(TARGETS)