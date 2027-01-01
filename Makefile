CFLAGS = -std=c99 -Wall -Wextra -Werror -pedantic
CORE = control.c input.c
.PHONY: test clean
test: test_control test_input
	./test_control
	./test_input
	python3 -m unittest -v test_audit_avr
	python3 -m unittest discover -s tests -v
test_control: control.c control.h test_control.c
	$(CC) $(CFLAGS) control.c test_control.c -o $@
clean:
	rm -f test_control test_input simulator
simulator test_input: %: %.c $(CORE) control.h input.h
	$(CC) $(CFLAGS) $(CORE) $< -o $@
