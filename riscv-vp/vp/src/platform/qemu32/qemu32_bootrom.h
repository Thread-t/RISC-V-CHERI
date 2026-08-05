#ifndef QEMU_BOOTROM_H
#define QEMU_BOOTROM_H

#include <stdint.h>
#include <boost/iostreams/device/mapped_file.hpp>
#include <iostream>

#include "bus.h"
#include "load_if.h"

#include <tlm_utils/simple_target_socket.h>
#include <tlm_utils/payload_extension.h>
#include <systemc>

struct BootROM : public sc_core::sc_module {
	tlm_utils::simple_target_socket<BootROM> tsock;

	uint32_t boot_rom[16] = {
        0x00000297, 0x02828613, 0xf1402573, 0x0202a583,
        0x0182a283, 0x00028067, 0x80000000, 0x00000000,
        0x8f000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000
    };
	uint8_t size;
	bool read_only;

	BootROM(sc_core::sc_module_name, uint8_t size = 64, bool read_only = true)
	    : size(size), read_only(read_only) {
		tsock.register_b_transport(this, &BootROM::transport);
		tsock.register_get_direct_mem_ptr(this, &BootROM::get_direct_mem_ptr);
		tsock.register_transport_dbg(this, &BootROM::transport_dbg);
	}

	~BootROM(void) = default;

	void write_data(unsigned addr, const uint8_t *src, unsigned num_bytes) {
		assert(addr + num_bytes <= size);

		memcpy( ((uint8_t *)boot_rom + addr), src, num_bytes );
	}

	void read_data(unsigned addr, uint8_t *dst, unsigned num_bytes) {
		assert(addr + num_bytes <= size);

		memcpy(dst, ((uint8_t *)boot_rom + addr), num_bytes);
	}

	void transport(tlm::tlm_generic_payload &trans, sc_core::sc_time &delay) {
		transport_dbg(trans);
/*spandan----------------------------------------------*/
#if defined(QEMU)
		delay += sc_core::SC_ZERO_TIME;
#else
		delay += sc_core::sc_time(10, sc_core::SC_NS);
#endif
/*spandan----------------------------------------------*/
	}

	unsigned transport_dbg(tlm::tlm_generic_payload &trans) {
		tlm::tlm_command cmd = trans.get_command();
		unsigned addr = trans.get_address();
		auto *ptr = trans.get_data_ptr();
		auto len = trans.get_data_length();
		tlm_utils::Type datatype = tlm_utils::Type::DATA; //spandan : define a variable for datatype


		/*spandan-----------------------------------*/
		auto* ext = trans.get_extension<tlm_utils::PayloadExtension>();
		if (ext) {
			datatype = ext->payload_type;
		}
		/*spandan-----------------------------------*/

		if (cmd == tlm::TLM_WRITE_COMMAND) {

			switch (datatype) {
				case tlm_utils::Type::DATA:
					write_data(addr, ptr, len);
					break;
				default:
					throw std::runtime_error("Only writing data is allowed at address " + std::to_string(addr));
					break;
			}
		
		} else if (cmd == tlm::TLM_READ_COMMAND) {

			switch (datatype) {
				case tlm_utils::Type::DATA:
					read_data(addr, ptr, len);
					break;
				default:
					throw std::runtime_error("Only reading data is allowed at address " + std::to_string(addr));
					break;
			}

		} else {
			sc_assert(false && "unsupported tlm command");
		}

		return len;
	}

	bool get_direct_mem_ptr(tlm::tlm_generic_payload &trans, tlm::tlm_dmi &dmi) {
		(void)trans;
		dmi.set_start_address(0);
		dmi.set_end_address(size);
		dmi.set_dmi_ptr((uint8_t *)boot_rom);
		if (read_only)
			dmi.allow_read();
		else
			dmi.allow_read_write();
		return true;
	}


};

#endif  // QEMU_BOOTROM_H
