OBJECTS  = bootstrap.o main.o
CFLAGS   = -march=rv32imac -mabi=ilp32 -ffreestanding -fno-builtin
LDFLAGS  = -nostdlib -nostartfiles -Wl,--no-relax -T link.ld -Wl,-e,_start

include ../Makefile.common
