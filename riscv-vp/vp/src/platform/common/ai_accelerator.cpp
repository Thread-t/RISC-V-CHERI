#include "ai_accelerator.h"

#include <algorithm>

AIAccelerator::AIAccelerator(sc_core::sc_module_name, uint32_t irqsrc) : plic(nullptr), irq(irqsrc) {
	tsock.register_b_transport(this, &AIAccelerator::transport);

	router.add_register_bank({
		{REG_CTRL_ADDR, &ctrl},
		{REG_STATUS_ADDR, &status},
		{REG_IRQ_EN_ADDR, &irq_en},
		{REG_IRQ_STATUS_ADDR, &irq_status},
		{REG_LEN_ADDR, &len},
		{REG_RESULT_ADDR, &result},
		{REG_A0_ADDR + 0 * 4, &a[0]},
		{REG_A0_ADDR + 1 * 4, &a[1]},
		{REG_A0_ADDR + 2 * 4, &a[2]},
		{REG_A0_ADDR + 3 * 4, &a[3]},
		{REG_A0_ADDR + 4 * 4, &a[4]},
		{REG_A0_ADDR + 5 * 4, &a[5]},
		{REG_A0_ADDR + 6 * 4, &a[6]},
		{REG_A0_ADDR + 7 * 4, &a[7]},
		{REG_A0_ADDR + 8 * 4, &a[8]},
		{REG_A0_ADDR + 9 * 4, &a[9]},
		{REG_A0_ADDR + 10 * 4, &a[10]},
		{REG_A0_ADDR + 11 * 4, &a[11]},
		{REG_A0_ADDR + 12 * 4, &a[12]},
		{REG_A0_ADDR + 13 * 4, &a[13]},
		{REG_A0_ADDR + 14 * 4, &a[14]},
		{REG_A0_ADDR + 15 * 4, &a[15]},
		{REG_B0_ADDR + 0 * 4, &b[0]},
		{REG_B0_ADDR + 1 * 4, &b[1]},
		{REG_B0_ADDR + 2 * 4, &b[2]},
		{REG_B0_ADDR + 3 * 4, &b[3]},
		{REG_B0_ADDR + 4 * 4, &b[4]},
		{REG_B0_ADDR + 5 * 4, &b[5]},
		{REG_B0_ADDR + 6 * 4, &b[6]},
		{REG_B0_ADDR + 7 * 4, &b[7]},
		{REG_B0_ADDR + 8 * 4, &b[8]},
		{REG_B0_ADDR + 9 * 4, &b[9]},
		{REG_B0_ADDR + 10 * 4, &b[10]},
		{REG_B0_ADDR + 11 * 4, &b[11]},
		{REG_B0_ADDR + 12 * 4, &b[12]},
		{REG_B0_ADDR + 13 * 4, &b[13]},
		{REG_B0_ADDR + 14 * 4, &b[14]},
		{REG_B0_ADDR + 15 * 4, &b[15]},
		{REG_C0_ADDR + 0 * 4, &c[0]},
		{REG_C0_ADDR + 1 * 4, &c[1]},
		{REG_C0_ADDR + 2 * 4, &c[2]},
		{REG_C0_ADDR + 3 * 4, &c[3]},
		{REG_C0_ADDR + 4 * 4, &c[4]},
		{REG_C0_ADDR + 5 * 4, &c[5]},
		{REG_C0_ADDR + 6 * 4, &c[6]},
		{REG_C0_ADDR + 7 * 4, &c[7]},
		{REG_C0_ADDR + 8 * 4, &c[8]},
		{REG_C0_ADDR + 9 * 4, &c[9]},
		{REG_C0_ADDR + 10 * 4, &c[10]},
		{REG_C0_ADDR + 11 * 4, &c[11]},
		{REG_C0_ADDR + 12 * 4, &c[12]},
		{REG_C0_ADDR + 13 * 4, &c[13]},
		{REG_C0_ADDR + 14 * 4, &c[14]},
		{REG_C0_ADDR + 15 * 4, &c[15]},
	})
	    .register_handler(this, &AIAccelerator::register_access_callback);

	SC_THREAD(MAC);
}

void AIAccelerator::reset_state() {
	status = 0;
	irq_status = 0;
	result = 0;
	len = 0;
	a.fill(0);
	b.fill(0);
	c.fill(0);
	ctrl = 0;
	pending_op = 0;
}

void AIAccelerator::register_access_callback(const vp::map::register_access_t &r) {
	bool start_requested = false;
	uint32_t requested_ctrl = 0;

	if (r.write) {
		if (r.vptr == &ctrl) {
			requested_ctrl = r.nv;
			if ((requested_ctrl & 0x4u) != 0u) {
				reset_state();
			}
			if ((requested_ctrl & 0x1u) != 0u) {
				pending_op = 1;
				start_requested = true;
			}
			if ((requested_ctrl & 0x2u) != 0u) {
				pending_op = 2;
				start_requested = true;
			}
		}
	}

	r.fn();

	if (start_requested) {
		status = 1;
		start_event.notify();
	}
}

void AIAccelerator::transport(tlm::tlm_generic_payload &trans, sc_core::sc_time &delay) {
	router.transport(trans, delay);
}

void AIAccelerator::run_dot_product() {
	const auto active_len = std::min<uint32_t>(len, static_cast<uint32_t>(a.size()));
	if (active_len == 0) {
		status = 0;
		return;
	}

	uint32_t acc = 0;
	for (uint32_t i = 0; i < active_len; ++i) {
		acc += a[i] * b[i];
	}

	result = acc;
	status = 2;
	irq_status = 1;
	if ((irq_en & 0x1u) != 0 && plic) {
		plic->gateway_trigger_interrupt(irq);
	}
}

void AIAccelerator::run_blocked_matmul() {
	for (auto &entry : c) {
		entry = 0;
	}

	for (uint32_t row = 0; row < MATRIX_TILE_SIZE; ++row) {
		for (uint32_t col = 0; col < MATRIX_TILE_SIZE; ++col) {
			uint32_t acc = 0;
			for (uint32_t k = 0; k < MATRIX_TILE_SIZE; ++k) {
				acc += a[row * MATRIX_TILE_SIZE + k] * b[k * MATRIX_TILE_SIZE + col];
			}
			c[row * MATRIX_TILE_SIZE + col] = acc;
		}
	}

	result = c[0];
	status = 2;
	irq_status = 1;
	if ((irq_en & 0x1u) != 0 && plic) {
		plic->gateway_trigger_interrupt(irq);
	}
}

void AIAccelerator::MAC() {
	while (true) {
		wait(start_event);

		const auto op = pending_op;
		pending_op = 0;
		if (op == 1u) {
			run_dot_product();
		} else if (op == 2u) {
			run_blocked_matmul();
		} else {
			status = 0;
		}
	}
}
