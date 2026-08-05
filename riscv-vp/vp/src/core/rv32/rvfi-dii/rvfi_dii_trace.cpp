#include <iostream>
#include "rvfi_dii_trace.h"

void print_rvfi_dii_trace(const rvfi_dii_trace_t *rvfi_dii_trace) {
    if (!rvfi_dii_trace) return;

    //std::cout << "RVFI-DII Trace:" << std::endl;
    //std::cout << "  Order: " << rvfi_dii_trace->rvfi_dii_order << std::endl;
    //std::cout << "  PC (before): 0x" << std::hex << rvfi_dii_trace->rvfi_dii_pc_rdata << std::dec << std::endl;
    //std::cout << "  PC (after): 0x" << std::hex << rvfi_dii_trace->rvfi_dii_pc_wdata << std::dec << std::endl;
    std::cout << "  Instruction: " << std::hex << rvfi_dii_trace->rvfi_dii_insn << std::dec << std::endl;
    //std::cout << "  RS1 Data: 0x" << std::hex << rvfi_dii_trace->rvfi_dii_rs1_data << std::dec << std::endl;
    //std::cout << "  RS2 Data: 0x" << std::hex << rvfi_dii_trace->rvfi_dii_rs2_data << std::dec << std::endl;
    if (rvfi_dii_trace->rvfi_dii_rd_addr != 0) {
        std::cout << "  x" << std::dec << +rvfi_dii_trace->rvfi_dii_rd_addr << " =";
        std::cout << " " << std::hex << rvfi_dii_trace->rvfi_dii_rd_wdata << std::dec << std::endl;
    }
    
    if (rvfi_dii_trace->rvfi_dii_mem_rmask != 0 || rvfi_dii_trace->rvfi_dii_mem_wmask != 0) {
        if (rvfi_dii_trace->rvfi_dii_mem_rmask != 0) {
            std::cout << "  MemRead[" << std::hex << rvfi_dii_trace->rvfi_dii_mem_addr << std::dec << "]" << " =";
            std::cout << "  " << std::hex << rvfi_dii_trace->rvfi_dii_mem_rdata << std::dec << std::endl;
        }
        if (rvfi_dii_trace->rvfi_dii_mem_wmask != 0) {
            std::cout << "  MemWrite[" << std::hex << rvfi_dii_trace->rvfi_dii_mem_addr << std::dec << "]" << " =";
            std::cout << "  " << std::hex << rvfi_dii_trace->rvfi_dii_mem_wdata << std::dec << std::endl;
        }
    }
    //std::cout << "  Memory Read Mask: " << rvfi_dii_trace->rvfi_dii_mem_rmask << std::endl;
    //std::cout << "  Memory Write Mask: " << rvfi_dii_trace->rvfi_dii_mem_wmask << std::endl;
    //std::cout << "  RS1 Address: " << rvfi_dii_trace->rvfi_dii_rs1_addr << std::endl;
    //std::cout << "  RS2 Address: " << rvfi_dii_trace->rvfi_dii_rs2_addr << std::endl;
    //std::cout << "  Trap Indicator: " << rvfi_dii_trace->rvfi_dii_trap << std::endl;
    //std::cout << "  Halt Indicator: " << rvfi_dii_trace->rvfi_dii_halt << std::endl;
    //std::cout << "  Interrupt Indicator: " << rvfi_dii_trace->rvfi_dii_intr << std::endl;
}