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
	ctrl = 0;
}

void AIAccelerator::register_access_callback(const vp::map::register_access_t &r) {
	if (r.write) {
		// If the control register is written to, check for the start and reset bits.
		if (r.vptr == &ctrl) {
			if (r.nv & 0x1u) {
				status = 1;
				start_event.notify(); // Notify the MAC thread to start processing when the start bit of ctrl register is set.
			}
			if (r.nv & 0x2u) {
				reset_state(); // Reset the state of the AI Accelerator when the reset bit in the ctrl register is set.
			}
		}
	}

	r.fn(); // Perform read/write operation on the register.
}

void AIAccelerator::transport(tlm::tlm_generic_payload &trans, sc_core::sc_time &delay) {
	router.transport(trans, delay);
}

void AIAccelerator::MAC() {
	while (true) {
		wait(start_event);

		const auto active_len = std::min<uint32_t>(len, static_cast<uint32_t>(a.size()));
		if (active_len == 0) {
			status = 0;
			continue;
		}
		
		//Simple MAC operation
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
}
