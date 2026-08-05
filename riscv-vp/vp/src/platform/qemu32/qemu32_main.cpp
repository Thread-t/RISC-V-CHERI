#include <cstdlib>
#include <ctime>

#include "qemu32_bootrom.h" //spandan : include the Boot ROM file
#include "core/common/clint.h"
#include "elf_loader.h"
#include "debug_memory.h"
#include "qemu32_uart.h"
#include "iss.h"
#include "mem.h"
#include "memory.h"
#include "memory_mapped_file.h"
#include "syscall.h"
#include "util/options.h"
#include "platform/common/options.h"
#include "gdb-mc/gdb_server.h"
#include "gdb-mc/gdb_runner.h"
#include "fe310_plic.h"
#include "ai_accelerator.h"

#include <boost/io/ios_state.hpp>
#include <boost/program_options.hpp>
#include <iomanip>
#include <iostream>


using namespace rv32;
namespace po = boost::program_options;

class BasicOptions : public Options {
   public:
	typedef unsigned int addr_t;

	std::string network_device;
	std::string test_signature;

	// spandan : Boot ROM start and end address
	addr_t bootrom_start_addr = 0x00001000;
	addr_t bootrom_end_addr = 0x0000103f;

	addr_t clint_start_addr = 0x02000000;
	addr_t clint_end_addr = 0x0200ffff;

	addr_t sys_start_addr = 0x02010000;
	addr_t sys_end_addr = 0x020103ff; // handled by using the ecall in qemu

	addr_t uart_start_addr = 0x10000000;
	addr_t uart_end_addr = uart_start_addr + 0xff;

	addr_t plic_start_addr = 0x0c000000;
	addr_t plic_end_addr = 0x0c5fffff;

	addr_t ai_accel_start_addr = 0x10002000;
	addr_t ai_accel_end_addr = 0x10002fff;

	addr_t ram_size = 64; // in unit MB
	addr_t mem_size = ram_size * 1024 * 1024;
	addr_t tag_space = mem_size/(8*BYTES_PER_TAG); //spandan : space for CHERI tags
	addr_t usable_mem_size = mem_size - tag_space; //spandan : tag space should not be accessible
	addr_t mem_start_addr = 0x80000000;
	addr_t mem_end_addr = mem_start_addr + usable_mem_size - 1; //spandan

	bool quiet = false;
	bool use_E_base_isa = false;

	OptionValue<unsigned long> entry_point;

	BasicOptions(void) {
		add_options()
			("ram-size", po::value<unsigned int>(&ram_size), "define the memory size (MB)")
			("use-E-base-isa", po::bool_switch(&use_E_base_isa), "use the E instead of the I integer base ISA")
			("entry-point", po::value<std::string>(&entry_point.option),"set entry point address (ISS program counter)");
	};

	void printValues(std::ostream& os) const override {
		os << std::hex;
		os << "mem_start_addr:\t" << +mem_start_addr << std::endl;
		os << "mem_end_addr:\t"   << +mem_end_addr   << std::endl;
		static_cast <const Options&>( *this ).printValues(os);
	}

	void parse(int argc, char **argv) override {
		Options::parse(argc, argv);

		std::cout << "RAM Size: " << ram_size << " MB" << std::endl;
		std::cout << "Entry Point: " << entry_point.option << std::endl;

		entry_point.finalize(parse_ulong_option);
		mem_size = ram_size * 1024 * 1024;
		tag_space = mem_size/(8*BYTES_PER_TAG); //spandan
		usable_mem_size = mem_size - tag_space; //spandan
		mem_end_addr = mem_start_addr + usable_mem_size - 1; //spandan
		std::cout << "Memory Start Addr: 0x" << std::hex << mem_start_addr << std::endl;
		std::cout << "Memory End Addr: 0x" << std::hex << mem_end_addr << std::endl;

	}
};


int sc_main(int argc, char **argv) {
	BasicOptions opt;
	opt.parse(argc, argv);

	std::srand(std::time(nullptr));  // use current time as seed for random generator

	tlm::tlm_global_quantum::instance().set(sc_core::sc_time(opt.tlm_global_quantum, sc_core::SC_NS));
	BootROM bootrom("BootROM"); // spandan : Construct Boot ROM
	ISS core(0, opt.use_E_base_isa); // warn 2
	SimpleMemory mem("SimpleMemory", opt.mem_size);
	ELFLoader loader(opt.input_program.c_str());
	SimpleBus<2, 7> bus("SimpleBus"); // spandan : Add another socket for Boot ROM
	CombinedMemoryInterface iss_mem_if("MemoryInterface", core);  // warn 1, loop
	SyscallHandler sys("SyscallHandler");
	CLINT<1> qemu32_clint("CLINT");
	Qemu32UART qemu32_uart("Qemu32UART", 6);
	AIAccelerator ai_accelerator("AIAccelerator", 7);
	//FE310_PLIC<1, 64, 96, 32> plic("PLIC");
	// spandan : QEMU has 127 interrupt sources
	// spandan : see qemu/include/hw/riscv/sifive_e.h line 84
	FE310_PLIC<1, 127, 127, 32> plic("PLIC"); // spandan
	DebugMemoryInterface dbg_if("DebugMemoryInterface");

	MemoryDMI dmi = MemoryDMI::create_start_size_mapping(mem.data, opt.mem_start_addr, mem.size);
	InstrMemoryProxy instr_mem(dmi, core);

	std::shared_ptr<BusLock> bus_lock = std::make_shared<BusLock>();
	iss_mem_if.bus_lock = bus_lock;

	instr_memory_if *instr_mem_if = &iss_mem_if;
	data_memory_if *data_mem_if = &iss_mem_if;
	if (opt.use_instr_dmi)
		instr_mem_if = &instr_mem;
	if (opt.use_data_dmi) {
		iss_mem_if.dmi_ranges.emplace_back(dmi);
	}

	uint64_t entry_point = loader.get_entrypoint();
	std::cout << "Entry point from ELF: 0x" << std::hex << loader.get_entrypoint() << std::endl;
	if (opt.entry_point.available) {
		std::cout << "Using entry point from options: 0x" << std::hex << opt.entry_point.value << std::endl;
		entry_point = opt.entry_point.value;
	} else {
		std::cout << "Entry point not available\n" << std::endl;
	}
	//loader.load_executable_image(mem, mem.size, opt.mem_start_addr);
	try {
		loader.load_executable_image(mem, opt.usable_mem_size, opt.mem_start_addr); //spandan : Max size of ELF file
																					//should be less than mem.size
	} catch(ELFLoader::load_executable_exception& e) {
		std::cerr << e.what() << std::endl;
		std::cerr << "Memory map: " << std::endl;
		opt.printValues(std::cerr);
		return -1;
	}

	/*
	 * The rv32 calling convention defaults to 32 bit, but as this Config is
	 * mainly used together with the syscall handler, this helps for certain floats.
	 * https://github.com/riscv-non-isa/riscv-elf-psabi-doc/blob/master/riscv-elf.adoc
	 */
	core.init(instr_mem_if, data_mem_if, &qemu32_clint, entry_point, rv32_align_address(opt.mem_end_addr));
	sys.init(mem.data, opt.mem_start_addr, loader.get_heap_addr());
	sys.register_core(&core);

	if (opt.intercept_syscalls)
		core.sys = &sys;
	core.error_on_zero_traphandler = opt.error_on_zero_traphandler;

	// address mapping
	{
		unsigned it = 0;
		bus.ports[it++] = new PortMapping(opt.bootrom_start_addr, opt.bootrom_end_addr); //spandan : New post for BOOt ROM
		bus.ports[it++] = new PortMapping(opt.mem_start_addr, opt.mem_end_addr);
		bus.ports[it++] = new PortMapping(opt.clint_start_addr, opt.clint_end_addr);
		bus.ports[it++] = new PortMapping(opt.uart_start_addr, opt.uart_end_addr);
		bus.ports[it++] = new PortMapping(opt.sys_start_addr, opt.sys_end_addr);
		bus.ports[it++] = new PortMapping(opt.plic_start_addr, opt.plic_end_addr);
		bus.ports[it++] = new PortMapping(opt.ai_accel_start_addr, opt.ai_accel_end_addr);
	}

	// connect TLM sockets
	iss_mem_if.isock.bind(bus.tsocks[0]);
	dbg_if.isock.bind(bus.tsocks[1]);

	{
		unsigned it = 0;
		bus.isocks[it++].bind(bootrom.tsock); // spandan : Bind to Boot ROM port
		bus.isocks[it++].bind(mem.tsock);
		bus.isocks[it++].bind(qemu32_clint.tsock);
		bus.isocks[it++].bind(qemu32_uart.tsock);
		bus.isocks[it++].bind(sys.tsock);
		bus.isocks[it++].bind(plic.tsock);
		bus.isocks[it++].bind(ai_accelerator.tsock);
	}

	// connect interrupt signals/communication
	qemu32_clint.target_harts[0] = &core;
	plic.target_harts[0] = &core;
	qemu32_uart.plic = &plic;
	ai_accelerator.plic = &plic;

	std::vector<debug_target_if *> threads;
	threads.push_back(&core);

	core.trace = opt.trace_mode;  
	/*spandan: set rvfi_dii_interface_t for core---------------------*/
	//auto rvfi_dii = std::make_shared<rvfi_dii_interface_t>(5431);
	//rvfi_dii->init();
	//core.set_rvfi_dii(rvfi_dii);
	/*spandan--------------------------------------------------------*/
	if (opt.use_debug_runner) {
		auto server = new GDBServer("GDBServer", threads, &dbg_if, opt.debug_port);
		new GDBServerRunner("GDBRunner", server, &core);
	} else {
		new DirectCoreRunner(core);
	}
	if (opt.quiet)
		sc_core::sc_report_handler::set_verbosity_level(sc_core::SC_NONE);
	sc_core::sc_start();
	if (!opt.quiet)
		core.show();
	if (opt.test_signature != "") {
		auto begin_sig = loader.get_begin_signature_address();
		auto end_sig = loader.get_end_signature_address();

		{
			boost::io::ios_flags_saver ifs(cout);
			std::cout << std::hex;
			std::cout << "begin_signature: " << begin_sig << std::endl;
			std::cout << "end_signature: " << end_sig << std::endl;
			std::cout << "signature output file: " << opt.test_signature << std::endl;
		}

		assert(end_sig >= begin_sig);
		assert(begin_sig >= opt.mem_start_addr);
		std::cout << "sig2\n" << std::endl;
		auto begin = begin_sig - opt.mem_start_addr;
		auto end = end_sig - opt.mem_start_addr;

		ofstream sigfile(opt.test_signature, ios::out);

		auto n = begin;
		while (n < end) {
			sigfile << std::hex << std::setw(2) << std::setfill('0') << (unsigned)mem.data[n];
			++n;
		}
	}

	return 0;
}