CFLAGS ?= -O2 -Wall -Wextra
xbox360: xbox360.c
	cc $(CFLAGS) -o $@ $< -framework IOKit -framework CoreFoundation

clean:
	rm -f xbox360

.PHONY: clean
