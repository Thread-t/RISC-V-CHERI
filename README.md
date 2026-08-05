The changes add a simple hardware accelerator into the virtual prototype (qemu_32.vp) using the same design style as other peripherals.

The implementation includes:
- a new MMIO peripheral,
- a register-based software interface,
- a simple computation engine,
- status and interrupt handling,
- software test code, (sw/basic-ai-accel/)
- and a host-side reference model.
