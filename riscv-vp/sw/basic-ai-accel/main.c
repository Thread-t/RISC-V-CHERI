#include <stdint.h>

static volatile char * const TERMINAL_ADDR = (char * const)0x10000000;

static volatile uint32_t * const AI_CTRL_ADDR   = (uint32_t * const)0x10002000;
static volatile uint32_t * const AI_STATUS_ADDR = (uint32_t * const)0x10002004;
static volatile uint32_t * const AI_A_ADDR      = (uint32_t * const)0x10002020;
static volatile uint32_t * const AI_B_ADDR      = (uint32_t * const)0x10002060;
static volatile uint32_t * const AI_C_ADDR      = (uint32_t * const)0x100020A0;

static const uint32_t A_VALS[16] = {
	1, 2, 3, 4,
	5, 6, 7, 8,
	9, 10, 11, 12,
	13, 14, 15, 16
};

static const uint32_t B_VALS[16] = {
	1, 0, 0, 0,
	0, 1, 0, 0,
	0, 0, 1, 0,
	0, 0, 0, 1
};

static void print_hex(uint32_t value) {
	static const char hex[] = "0123456789ABCDEF";
	for (int shift = 28; shift >= 0; shift -= 4) {
		*TERMINAL_ADDR = hex[(value >> shift) & 0xF];
	}
}

void init(void) {
	/* no special initialization required */
}

int main(void) {
	for (int i = 0; i < 16; ++i) {
		AI_A_ADDR[i] = A_VALS[i];
		AI_B_ADDR[i] = B_VALS[i];
	}

	*AI_CTRL_ADDR = 0x2;

	while (*AI_STATUS_ADDR != 2) {
		asm volatile ("" ::: "memory");
	}

	uint32_t checksum = 0;
	for (int i = 0; i < 16; ++i) {
		checksum += AI_C_ADDR[i];
	}

	*TERMINAL_ADDR = 'R';
	*TERMINAL_ADDR = ':';
	print_hex(checksum);
	*TERMINAL_ADDR = '\n';

	return 0;
}
