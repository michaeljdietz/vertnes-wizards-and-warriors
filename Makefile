CC     ?= cc
CFLAGS ?= -O2 -Wall -Wextra

all: ww_transform

ww_transform: ww_transform.c sha1.c
	$(CC) $(CFLAGS) -o $@ ww_transform.c sha1.c

clean:
	rm -f ww_transform
