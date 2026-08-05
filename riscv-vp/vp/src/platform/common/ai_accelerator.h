#pragma once

#include <array>
#include <stdint.h>

#include <systemc>
#include <tlm_utils/simple_target_socket.h>

#include "core/common/irq_if.h"
#include "util/tlm_map.h"

class AIAccelerator : public sc_core::sc_module {
public:
	using Register = uint32_t;

	static constexpr uint32_t REG_CTRL_ADDR = 0x00;
	static constexpr uint32_t REG_STATUS_ADDR = 0x04;
	static constexpr uint32_t REG_IRQ_EN_ADDR = 0x08;
	static constexpr uint32_t REG_IRQ_STATUS_ADDR = 0x0C;
	static constexpr uint32_t REG_LEN_ADDR = 0x10;
	static constexpr uint32_t REG_RESULT_ADDR = 0x14;
	static constexpr uint32_t REG_A0_ADDR = 0x20;
	static constexpr uint32_t REG_B0_ADDR = 0x60;

	interrupt_gateway *plic;
	tlm_utils::simple_target_socket<AIAccelerator> tsock;

	AIAccelerator(sc_core::sc_module_name, uint32_t irqsrc);

	SC_HAS_PROCESS(AIAccelerator);

private:
	void transport(tlm::tlm_generic_payload &, sc_core::sc_time &);
	void register_access_callback(const vp::map::register_access_t &);
	void MAC();
	void reset_state();

	uint32_t irq;
	Register ctrl = 0;
	Register status = 0;
	Register irq_en = 0;
	Register irq_status = 0;
	Register len = 0;
	Register result = 0;
	// A and B are the input vectors for the Simple MAC operation. 
	//Each vector has a maximum length of 16 elements.
	std::array<Register, 16> a{};
	std::array<Register, 16> b{};

	// start event is used to trigger the MAC operation when the start bit in the control register is set.
	sc_core::sc_event start_event;
	// router is used to map the registers of the AI Accelerator to their respective addresses.
	vp::map::LocalRouter router = {"AI-ACCEL"};
};
