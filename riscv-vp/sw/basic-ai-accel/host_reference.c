#include <stdint.h>
#include <stdio.h>

struct ai_accel_regs {
	uint32_t ctrl;
	uint32_t status;
	uint32_t irq_en;
	uint32_t irq_status;
	uint32_t len;
	uint32_t result;
	uint32_t a[16];
	uint32_t b[16];
};

static void run_dot_product(struct ai_accel_regs *regs) {
	regs->status = 1;
	uint32_t acc = 0;
	for (uint32_t i = 0; i < regs->len; ++i) {
		acc += regs->a[i] * regs->b[i];
	}
	regs->result = acc;
	regs->status = 2;
}

int main(void) {
	struct ai_accel_regs regs = {0};
	for (int i = 0; i < 4; ++i) {
		regs.a[i] = 1 + i;
		regs.b[i] = 5 + i;
	}
	regs.len = 4;
	run_dot_product(&regs);

	printf("result=%u\n", regs.result);
	return regs.result == 70 ? 0 : 1;
}
