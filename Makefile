CFLAGS = -std=c99 -Wall -Wextra -Werror -pedantic
.PHONY: test clean
test: test_control
	./test_control
test_control: control.c control.h test_control.c
	$(CC) $(CFLAGS) control.c test_control.c -o $@
clean:
	rm -f test_control simulator
simulator: control.c control.h simulator.c
	$(CC) $(CFLAGS) control.c simulator.c -o $@
