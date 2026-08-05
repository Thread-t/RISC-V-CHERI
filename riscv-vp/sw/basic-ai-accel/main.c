#include <stdint.h>

static volatile char * const TERMINAL_ADDR = (char * const)0x10000000;

static volatile uint32_t * const AI_CTRL_ADDR   = (uint32_t * const)0x10002000;
static volatile uint32_t * const AI_STATUS_ADDR = (uint32_t * const)0x10002004;
static volatile uint32_t * const AI_LEN_ADDR    = (uint32_t * const)0x10002010;
static volatile uint32_t * const AI_RESULT_ADDR = (uint32_t * const)0x10002014;
static volatile uint32_t * const AI_A_ADDR      = (uint32_t * const)0x10002020;
static volatile uint32_t * const AI_B_ADDR      = (uint32_t * const)0x10002060;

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
	const uint32_t a_vals[] = {1, 2, 3, 4};
	const uint32_t b_vals[] = {5, 6, 7, 8};

	for (int i = 0; i < 4; ++i) {
		AI_A_ADDR[i] = a_vals[i];
		AI_B_ADDR[i] = b_vals[i];
	}

	*AI_LEN_ADDR = 4;
	*AI_CTRL_ADDR = 0x1;

	while (*AI_STATUS_ADDR != 2) {
		asm volatile ("" ::: "memory");
	}

	*TERMINAL_ADDR = 'R';
	*TERMINAL_ADDR = ':';
	print_hex(*AI_RESULT_ADDR);
	*TERMINAL_ADDR = '\n';

	return 0;
}
