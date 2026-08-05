import re
import sys

# Buffer to store the last N instruction states for debugging
history = []
MAX_HISTORY = 5

def update_history(vp_pc, qemu_pc, vp_instr, qemu_instr, vp_regs, qemu_regs, vp_line, qemu_line, vp_mem, qemu_mem):
    """Takes a snapshot of what both systems did during a single step."""
    history.append({
        'vp_pc': vp_pc,
        'qemu_pc': qemu_pc,
        'vp_instr': vp_instr,
        'qemu_instr': qemu_instr,
        'vp_reg': vp_regs.copy(),
        'qemu_reg': qemu_regs.copy(),
        'vp_line': vp_line,
        'qemu_line': qemu_line,
        'vp_mem': vp_mem,
        'qemu_mem': qemu_mem
    })
    # Keep only the most recent steps to save memory
    if len(history) > MAX_HISTORY:
        history.pop(0)

def print_history():
    """Prints the snapshots when an error is found so you can see what went wrong."""
    print(f"\n--- Execution History (Last {len(history)} instructions) ---")
    for i, step in enumerate(history):
        print(f"Step {i}: VP Line={step['vp_line']} | QEMU Line={step['qemu_line']}")
        print(f"  VP PC={step['vp_pc']} | QEMU PC={step['qemu_pc']}")
        print(f"  VP Instr={step['vp_instr']} | QEMU Instr={step['qemu_instr']}")
        print(f"  VP Regs:   {step['vp_reg']}")
        print(f"  QEMU Regs: {step['qemu_reg']}")
        if step['vp_mem'] or step['qemu_mem']:
            print(f"  VP Mem:    {step['vp_mem']}")
            print(f"  QEMU Mem:  {step['qemu_mem']}")
    print("-" * 60)

def parse_memory_event(line, is_vp=False):
    """Translates the memory read/write logs into a standard format."""
    if is_vp:
        # Match VP style: MemRead[80019880] =  400
        match = re.search(r'Mem(Read|Write)\[([0-9a-fA-F]+)\]\s*=\s*([0-9a-fA-F]+)', line)
        if match:
            return {
                'type': match.group(1).lower(), 
                'addr': match.group(2).lstrip('0') or '0', 
                'val': match.group(3).lstrip('0') or '0'
            }
    else:
        # Match standard QEMU style: Memory Read [00001020] = 8f000000
        std_match = re.search(r'Memory (Read|Write) \[([0-9a-fA-F]+)\]\s*=\s*([0-9a-fA-F]+)', line)
        if std_match:
            return {
                'type': std_match.group(1).lower(), 
                'addr': std_match.group(2).lstrip('0') or '0', 
                'val': std_match.group(3).lstrip('0') or '0'
            }
        
        # Match QEMU Capability style: Cap Memory Write [800195e8] = v:1 PESBT:4578aa00 ...
        cap_match = re.search(r'Cap Memory (Read|Write) \[([0-9a-fA-F]+)\]\s*=\s*(.*)', line)
        if cap_match:
            return {
                'type': cap_match.group(1).lower(), 
                'addr': cap_match.group(2).lstrip('0') or '0', 
                'val': cap_match.group(3).strip() 
            }
    return None

def parse_vp_log(filepath):
    """Reads the custom Virtual Prototype notebook line by line."""
    with open(filepath, 'r') as f:
        current_inst = None
        for line_num, line in enumerate(f, 1):
            line = line.strip()
            
            pc_match = re.search(r'pc\s+([0-9a-fA-F]+):', line)
            if pc_match:
                if current_inst and 'instr' in current_inst:
                    yield current_inst
                
                pc_val = pc_match.group(1).lstrip('0') or '0'
                current_inst = {'pc': pc_val, 'regs': {}, 'mem': [], 'line': line_num}
                continue
                
            if not current_inst:
                continue
                
            mem_event = parse_memory_event(line, is_vp=True)
            if mem_event:
                mem_event['line'] = line_num
                current_inst['mem'].append(mem_event)
                continue

            instr_match = re.search(r'Instruction:\s+([0-9a-fA-F]+)', line)
            if instr_match:
                current_inst['instr'] = instr_match.group(1).zfill(8).lower()
                continue
                
            reg_match = re.search(r'^x(\d+)\s*=\s*([0-9a-fA-F]+)', line)
            if reg_match:
                reg_num = int(reg_match.group(1))
                reg_val = reg_match.group(2).lstrip('0') or '0'
                current_inst['regs'][reg_num] = reg_val.lower()
                
        if current_inst and 'instr' in current_inst:
            yield current_inst

def parse_qemu_log(filepath):
    """Reads the official QEMU notebook line by line."""
    with open(filepath, 'r') as f:
        current_inst = None
        pending_interrupt = False #initialize the interrupt flag to False
        for line_num, line in enumerate(f, 1):
            line = line.strip()
            
            # --- NEW: Detect Interrupt / Mode Switch headers ---
            # when a Program Counter mismatch occurs, the script checks if QEMU just entered a trap handler
            
            if '-> Interrupt' in line or 'Switch to Machine mode' in line or 'Exception' in line:
                pending_interrupt = True
                continue
            
            pc_match = re.match(r'\[\d+:\d+\]\s+0x([0-9a-fA-F]+):\s+([0-9a-fA-F]+)', line)
            if pc_match:
                if current_inst:
                    yield current_inst
            # Instead of reporting a mismatch, the script automatically pauses comparison and fast-forwards 
            # QEMU through the entire interrupt routine until QEMU's PC returns to matching the VP's current PC. 
            # Once realigned, normal step-by-step verification resumes immediately.
                pc_val = pc_match.group(1).lstrip('0') or '0'
                instr_val = pc_match.group(2).zfill(8).lower()
                current_inst = {
                    'pc': pc_val, 
                    'instr': instr_val, 
                    'regs': {}, 
                    'mem': [], 
                    'line': line_num,
                    'interrupt_event': pending_interrupt
                }
                pending_interrupt = False
                continue
                
            if not current_inst:
                continue
                
            mem_event = parse_memory_event(line, is_vp=False)
            if mem_event:
                mem_event['line'] = line_num
                current_inst['mem'].append(mem_event)
                continue

            x_match = re.search(r'Write [xc](\d+)/[^\s]+\s*=\s*([0-9a-fA-F]+)', line)
            if x_match:
                reg_num = int(x_match.group(1))
                reg_val = x_match.group(2).lstrip('0') or '0'
                current_inst['regs'][reg_num] = reg_val.lower()

        if current_inst:
            yield current_inst

def compare_traces(vp_log, qemu_log):
    """The Auditor: Compares the two notebooks step-by-step."""
    vp_gen = parse_vp_log(vp_log)
    qemu_gen = parse_qemu_log(qemu_log)
    
    print("Starting trace comparison...")
    
    try:
        vp_inst = next(vp_gen)
        qemu_inst = next(qemu_gen)
    except StopIteration:
        print("One of the log files is empty.")
        return

    # --- SYNCHRONIZATION PHASE ---
    if vp_inst['pc'] != qemu_inst['pc']:
        print(f"[Sync] Fast-forwarding QEMU to match VP starting PC ({vp_inst['pc']})...")
        while qemu_inst['pc'] != vp_inst['pc']:
            try:
                qemu_inst = next(qemu_gen)
            except StopIteration:
                print("[!] Reached the end of QEMU log without finding the VP starting PC.")
                return
        print(f"[Sync] Success! Traces are aligned at PC: {vp_inst['pc']}\n")

    # --- COMPARISON PHASE ---
    inst_count = 1
    
    while True:
        # Print line_num and line_num-1 irrespective of mismatch: enable if need to check all the line by line instructions from both traces
        # print(f"Step #{inst_count} | VP Lines: {vp_inst['line']-1}, {vp_inst['line']} | QEMU Lines: {qemu_inst['line']-1}, {qemu_inst['line']}")
        # 1. Take a snapshot for our history records
        update_history(vp_inst['pc'], qemu_inst['pc'], vp_inst['instr'], qemu_inst['instr'], vp_inst['regs'], qemu_inst['regs'],
                       vp_inst['line'], qemu_inst['line'], vp_inst['mem'], qemu_inst['mem'])

        mismatch_found = False
        qemu_rollback = False
        reg_mismatch = False
        mem_val_mismatch = False

        # 2. Compare Program Counter & Handle Asynchronous Interrupts
        if vp_inst['pc'] != qemu_inst['pc']:
            # Check if QEMU just entered an Interrupt Service Routine (or trap vector 0x80000080)
            is_interrupt_entry = qemu_inst.get('interrupt_event') or qemu_inst['pc'] == '80000080'
            
            if is_interrupt_entry:
                print(f"\n[Sync] Asynchronous Interrupt detected in QEMU at line {qemu_inst['line']} (PC: {qemu_inst['pc']}).")
                print(f"[Sync] Fast-forwarding VP through Interrupt Service Routine (ISR) until it returns to QEMU PC ({qemu_inst['pc']})...")
                
                skipped_count = 0
                while qemu_inst['pc'] != vp_inst['pc']:
                    try:
                        vp_inst = next(vp_gen)
                        skipped_count += 1
                    except StopIteration:
                        print("\n[!] Reached the end of VP log while fast-forwarding through interrupt handler.")
                        return
                        
                print(f"[Sync] Success! Skipped {skipped_count} ISR instructions. Traces realigned at PC: {vp_inst['pc']}\n")
                # Now that PCs match, we allow execution to proceed to check instr, regs, and mem below!
            else:
                print(f"\n[!] CONTROL FLOW DIVERGENCE at Aligned Instruction #{inst_count}")
                print(f"VP PC:   {vp_inst['pc']} (line {vp_inst['line']})")
                print(f"QEMU PC: {qemu_inst['pc']} (line {qemu_inst['line']})")
                mismatch_found = True
            
        # 3. Compare Instruction Code
        if not mismatch_found and vp_inst['instr'] != qemu_inst['instr']:
            print(f"\n[!] INSTRUCTION DECODE MISMATCH at Aligned Instruction #{inst_count}")
            print(f"VP Instr:   {vp_inst['instr']} (line {vp_inst['line']})")
            print(f"QEMU Instr: {qemu_inst['instr']} (line {qemu_inst['line']})")
            mismatch_found = True

        # 4. Compare Register Updates
        if not mismatch_found:
            common_regs = set(vp_inst['regs'].keys()).intersection(set(qemu_inst['regs'].keys()))
            for reg in common_regs:
                if vp_inst['regs'][reg] != qemu_inst['regs'][reg]:
                    print(f"\n[!] REGISTER MISMATCH at Aligned Instruction #{inst_count}")
                    print(f"Register: x{reg} (or c{reg})")
                    print(f"VP Val:   {vp_inst['regs'][reg]} (line {vp_inst['line']})")
                    print(f"QEMU Val: {qemu_inst['regs'][reg]} (line {qemu_inst['line']})")
                    mismatch_found = True
                    reg_mismatch = True
                    break

        # 5. Compare Memory Read/Write Operations
        if not mismatch_found:
            vp_mem = vp_inst['mem']
            qemu_mem = qemu_inst['mem']
            
            if len(vp_mem) != len(qemu_mem):
                print(f"\n[!] MEMORY EVENT COUNT MISMATCH at Instruction #{inst_count}")
                print(f"VP line: {vp_inst['line']} | QEMU line: {qemu_inst['line']}")
                print(f"VP Memory Events:   {len(vp_mem)}")
                print(f"QEMU Memory Events: {len(qemu_mem)}")
                mismatch_found = True
                qemu_rollback = True
            else:
                for v_m, q_m in zip(vp_mem, qemu_mem):
                    if v_m['type'] != q_m['type'] or v_m['addr'] != q_m['addr']:
                        print(f"\n[!] MEMORY ACCESS MISMATCH at Instruction #{inst_count}")
                        print(f"VP   (line {v_m['line']}): {v_m['type'].upper()} Address: {v_m['addr']}")
                        print(f"QEMU (line {q_m['line']}): {q_m['type'].upper()} Address: {q_m['addr']}")
                        mismatch_found = True
                        break
                    
                    # --- CHERI Security Tag Handler ---
                    vp_val = v_m['val']
                    qemu_val = q_m['val']
                    
                    if 'Cursor:' in qemu_val:
                        cursor_match = re.search(r'Cursor:([0-9a-fA-F]+)', qemu_val)
                        if cursor_match:
                            qemu_val = cursor_match.group(1).lstrip('0') or '0'

                    if vp_val != qemu_val:
                        print(f"\n[!] MEMORY VALUE MISMATCH at Instruction #{inst_count}")
                        print(f"Target Address: {v_m['addr']}")
                        print(f"VP   (line {v_m['line']}): {v_m['val']}")
                        print(f"QEMU (line {q_m['line']}): {q_m['val']}")
                        mismatch_found = True
                        mem_val_mismatch = True
                        break

        # --- Interactive Pause on Mismatch ---
        if mismatch_found and qemu_rollback:
            print(f"QEMU rollback event: fast-forwarding to sychronize with VP")
            qemu_inst = next(qemu_gen)
            while qemu_inst['pc'] != vp_inst['pc']:
                try:
                    qemu_inst = next(qemu_gen)
                except StopIteration:
                    print("\n[!] Reached the end of QEMU log while fast-forwarding through QEMU rollback.")
                    return
            
        elif mismatch_found and mem_val_mismatch and not(reg_mismatch):
            print(f"Register values match for QEMU and VP")
            
        elif mismatch_found:
            print_history()
            user_choice = input("\n[?] Mismatch detected. Press Enter (or 'c') to continue, or 'q' to quit: ").strip().lower()
            if user_choice == 'q':
                print("Exiting trace comparison.")
                return

        # 6. Turn the page to the next instruction
        try:
            vp_inst = next(vp_gen)
            qemu_inst = next(qemu_gen)
            inst_count += 1
        except StopIteration:
            # We reached the end of one of the files without any divergence
            print(f"\nReached the end of a trace file. Executed and verified {inst_count - 1} aligned instructions.")
            
            # Print the final line numbers from the last successful comparison
            print("-" * 60)
            print("Final Execution Status:")
            print(f"Last parsed VP line:   {vp_inst['line']}")
            print(f"Last parsed QEMU line: {qemu_inst['line']}")
            print("-" * 60)
            break

if __name__ == "__main__":
    compare_traces('fatfs-shell_vp.log', 'fatfs-shell-trace_dtiming.log')
