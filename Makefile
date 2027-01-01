CFLAGS = -std=c99 -Wall -Wextra -Werror -pedantic
CORE = control.c input.c
.PHONY: test clean
test: test_control test_input test_adapter test_sony
	./test_control
	./test_input
	./test_adapter
	./test_sony
	python3 -m unittest -v test_audit_avr
	python3 -m unittest discover -s tests -v
test_control: control.c control.h test_control.c
	$(CC) $(CFLAGS) control.c test_control.c -o $@
clean:
	rm -f test_control test_input test_adapter test_sony simulator adapter.avr.o
simulator test_input: %: %.c $(CORE) control.h input.h
	$(CC) $(CFLAGS) $(CORE) $< -o $@

test_adapter: test_adapter.c adapter.c adapter.h $(CORE) control.h input.h
	$(CC) $(CFLAGS) $(CORE) adapter.c test_adapter.c -o $@

.PHONY: avr-check
avr-check:
	avr-gcc -mmcu=atxmega128a1u -Os -fno-tree-switch-conversion $(CFLAGS) -r -nostdlib $(CORE) adapter.c sony.c -lgcc -o adapter.avr.o
	avr-size adapter.avr.o
	@symbols=$$(avr-nm -u adapter.avr.o) && { test -z "$$symbols" || { echo "$$symbols"; exit 1; }; }

test_sony: test_sony.c sony.c sony.h adapter.c adapter.h $(CORE) control.h input.h
	$(CC) $(CFLAGS) $(CORE) adapter.c sony.c test_sony.c -o $@
