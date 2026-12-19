#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "logger.h"
#include "gm.h"
#include "gm2.h"
#include "abi.h"
#include "opcodes.h"
#include "memory.h"
#include "nanbox.h"
#include "heap.h"

static const int64_t INT48_MIN = -(1LL << 47);

static bool vm_read_byte(Vm *vm, uint8_t *out) {
    if (vm->ip >= vm->code_len) {
        LOG_ERROR("Read byte out of bounds: ip = %zu, code_len = %zu",
                  vm->ip, vm->code_len);
        vm->status = VM_FAULT_OOB;
        return false;
    }
    *out = vm->code[vm->ip++];
    return true;
}

static bool vm_data_offset(const Vm *vm, int64_t addr, size_t *out, size_t *end) {
    if (addr < 0) return false;

    if (vm->gm2) {
        if ((uint64_t)addr >= vm->data_len) return false;
        *out = (size_t)addr;
        return gm2_data_limit(vm, *out, end);
    }

    *end = vm->data_len;
    uint64_t absolute = (uint64_t)addr;
    if (absolute < vm->code_len) return false;

    uint64_t offset = absolute - vm->code_len;
    if (offset >= vm->data_len) return false;

    *out = offset;
    return true;
}

static bool vm_read_8byte(Vm *vm, uint64_t *out) {
    if (vm->ip > vm->code_len || vm->code_len - vm->ip < 8) {
        LOG_ERROR("Read 8 bytes out of bounds: ip = %zu, code_len = %zu",
                  vm->ip, vm->code_len);
        vm->status = VM_FAULT_OOB;
        return false;
    }
    const uint8_t *p = &vm->code[vm->ip];
    *out = (uint64_t)p[0]
         | ((uint64_t)p[1] << 8)
         | ((uint64_t)p[2] << 16)
         | ((uint64_t)p[3] << 24)
         | ((uint64_t)p[4] << 32)
         | ((uint64_t)p[5] << 40)
         | ((uint64_t)p[6] << 48)
         | ((uint64_t)p[7] << 56);
    vm->ip += 8;
    return true;
}

const char *vm_get_status(VmStatus s) {
    switch (s) {
        case VM_RUNNING:               return "Running";
        case VM_HALTED:                return "Halted";
        case VM_FAULT_BAD_OP:          return "Bad operation";
        case VM_FAULT_BAD_IP:          return "Bad instruction pointer";
        case VM_FAULT_OOB:             return "Out of bounds";
        case VM_FAULT_DIV_ZERO:        return "Division by zero";
        case VM_FAULT_STACK_OVERFLOW:  return "Stack overflow";
        case VM_FAULT_STACK_UNDERFLOW: return "Stack underflow";
        case VM_FAULT_BAD_FRAME:       return "Bad stack frame";
        case VM_FAULT_BAD_ADDR:        return "Bad memory address";
        case VM_FAULT_NULL_REF:        return "Null dereference";
        case VM_FAULT_OOM:             return "Out of memory";
        case VM_FAULT_TYPE:            return "Type check failed";
        default:                       return "Unknown";
    }
}

static int64_t arith_op_i64(Opcode op, int64_t a, int64_t b) {
    uint64_t r = 0;
    switch (op) {
        case OP_ADD_I: r = (uint64_t)a + (uint64_t)b; break;
        case OP_SUB_I: r = (uint64_t)a - (uint64_t)b; break;
        case OP_MUL_I: r = (uint64_t)a * (uint64_t)b; break;
        default:       return 0;
    }
    int64_t out;
    memcpy(&out, &r, sizeof(out));
    return out;
}

static double arith_op_double(Opcode op, double a, double b) {
    switch (op) {
        case OP_ADD_F: return a + b;
        case OP_SUB_F: return a - b;
        case OP_MUL_F: return a * b;
        case OP_DIV_F: return a / b;
        default:       return 0;
    }
}

static bool vm_relative_target(const Vm *vm, int64_t off, size_t *out) {
    uint64_t base = vm->ip;
    uint64_t target;

    if (off >= 0) {
        uint64_t delta = (uint64_t)off;
        if (delta > vm->code_len || base > vm->code_len - delta) {
            return false;
        }
        target = base + delta;
    }
    else {
        uint64_t delta = (uint64_t)(-(off + 1)) + 1;
        if (delta > base) return false;
        target = base - delta;
    }

    if (target >= vm->code_len) return false;
    *out = (size_t)target;
    return true;
}

static bool vm_jump(Vm *vm, int64_t off) {
    size_t target;
    if (!vm_relative_target(vm, off, &target)) {
        LOG_ERROR("Jump out of boundaries: ip=%zu off=%" PRId64,
                  vm->ip, off);
        vm->status = VM_FAULT_BAD_IP;
        return false;
    }
    vm->ip = target;
    return true;
}

static bool vm_call(Vm *vm, int64_t off) {
    size_t target;
    if (!vm_relative_target(vm, off, &target)) {
        LOG_ERROR("Call out of boundaries: ip=%zu off=%" PRId64,
                  vm->ip, off);
        vm->status = VM_FAULT_BAD_IP;
        return false;
    }
    if (!stack_push(vm, vm->ip)) return false;
    vm->ip = target;
    return true;
}


void vm_execute_step(Vm *vm) {
    if (vm->status != VM_RUNNING) return;

    uint8_t opcode;
    if (!vm_read_byte(vm, &opcode)) return;

    switch ((Opcode)opcode) {
        case OP_NOP:
            break;

        case OP_HALT:
            vm->status = VM_HALTED;
            break;

        case OP_LOAD_I: {
            uint8_t  dst;
            uint64_t imm;
            if (!vm_read_byte(vm, &dst) || !vm_read_8byte(vm, &imm)) break;
            int64_t val;
            memcpy(&val, &imm, sizeof(val));
            vm->regs[dst] = nb_box_int(val);
            break;
        }

        case OP_LOAD_F: {
            uint8_t  dst;
            uint64_t imm;
            if (!vm_read_byte(vm, &dst) || !vm_read_8byte(vm, &imm)) break;
            double d;
            memcpy(&d, &imm, sizeof(d));
            vm->regs[dst] = nb_box_double(d);
            break;
        }

        case OP_MOV: {
            uint8_t dst, src;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &src)) break;
            vm->regs[dst] = vm->regs[src];
            break;
        }

        case OP_ADD_I:
        case OP_SUB_I:
        case OP_MUL_I: {
            uint8_t dst, a, b;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &a) || !vm_read_byte(vm, &b)) break;
            int64_t x = nb_as_int(vm->regs[a]); int64_t y = nb_as_int(vm->regs[b]);
            vm->regs[dst] = nb_box_int(arith_op_i64(opcode, x, y));
            break;
        }
        case OP_DIV_I: {
            uint8_t dst, a, b;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &a) || !vm_read_byte(vm, &b)) break;
            int64_t x = nb_as_int(vm->regs[a]); int64_t y = nb_as_int(vm->regs[b]);
            if (y == 0) { vm->status = VM_FAULT_DIV_ZERO; break; }
            if (x == INT48_MIN && y == -1) {
                vm->regs[dst] = nb_box_int(INT48_MIN);
                break;
            }
            vm->regs[dst] = nb_box_int(x / y);
            break;
        }

        case OP_ADD_F:
        case OP_SUB_F:
        case OP_MUL_F:
        case OP_DIV_F: {
            uint8_t dst, a, b;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &a) || !vm_read_byte(vm, &b)) break;
            double x = nb_as_double(vm->regs[a]);
            double y = nb_as_double(vm->regs[b]);
            vm->regs[dst] = nb_box_double(arith_op_double(opcode, x, y));
            break;
        }
        
        case OP_CMP_LT_I: {
            uint8_t dst, a, b;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &a) || !vm_read_byte(vm, &b)) break;
            vm->regs[dst] = nb_box_int(nb_as_int(vm->regs[a]) < nb_as_int(vm->regs[b]));
            break;
        }

        case OP_CMP_LT_F: {
            uint8_t dst, a, b;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &a) || !vm_read_byte(vm, &b)) break;
            vm->regs[dst] = nb_box_int(nb_as_double(vm->regs[a]) < nb_as_double(vm->regs[b]));
            break;
        }
        
        case OP_JMP: {
            uint64_t raw;
            int64_t off;
            if (!vm_read_8byte(vm, &raw)) break;
            memcpy(&off, &raw, sizeof(off));
            vm_jump(vm, off);
            break;
        }

        case OP_JMP_IF:
        case OP_JMP_IF_NOT: {
            uint8_t src;
            uint64_t raw;
            int64_t off;
            if (!vm_read_byte(vm, &src) || !vm_read_8byte(vm, &raw)) break;
            memcpy(&off, &raw, sizeof(off));
            bool take = nb_as_int(vm->regs[src]);
            if ((Opcode)opcode == OP_JMP_IF_NOT) take = !take;
            if (take) vm_jump(vm, off);
            break;
        }
            
        case OP_PRINT_I: {
            uint8_t src;
            if (!vm_read_byte(vm, &src)) break;
            printf("%"PRId64"\n", nb_as_int(vm->regs[src]));
            break;
        }
        
        case OP_PRINT_F: {
            uint8_t src;
            if (!vm_read_byte(vm, &src)) break;
            printf("%g\n", nb_as_double(vm->regs[src]));
            break;
        }

        case OP_ENTER: {
            uint64_t raw;
            int64_t val;
            if (!vm_read_8byte(vm, &raw)) break;
            memcpy(&val, &raw, sizeof(val));
            if (val < 0 || val % GM_STACK_ALIGN != 0) {
                LOG_ERROR("Argument of enter instruction "
                          "must be >= 0 and divisible by 8");
                vm->status = VM_FAULT_BAD_FRAME;
                break;
            }
            if (vm->regs[RSP] < vm->stack_base + (uint64_t)val + GM_STACK_ALIGN) {
                LOG_ERROR("Argument of enter instruction "
                          "must be less than space left on the stack");
                vm->status = VM_FAULT_STACK_OVERFLOW;
                break;
            }
            if (!stack_push(vm, vm->regs[RBP])) break;
            vm->regs[RBP] = vm->regs[RSP];
            vm->regs[RSP] -= (uint64_t)val;
            memset(&vm->mem[vm->regs[RSP]], 0, (size_t)val);
            break;
        }
        
        case OP_LEAVE: {
            uint64_t bp = vm->regs[RBP];
            if (bp < vm->regs[RSP]) {
                LOG_ERROR("Base pointer is further than stack pointer:"
                          " bp=%" PRIu64 ", rsp=%" PRIu64,
                          bp, vm->regs[RSP]);
                vm->status = VM_FAULT_BAD_FRAME;
                break;
            }
            if (bp > vm->stack_top - GM_STACK_ALIGN) {
                LOG_ERROR("Base pointer is bigger than stack top:"
                          " bp=%" PRIu64 ", top=%zu",
                          bp, vm->stack_top);
                vm->status = VM_FAULT_BAD_FRAME;
                break;
            }
            if (bp % GM_STACK_ALIGN != 0) {
                LOG_ERROR("Base pointer isn't aligned by %d bytes",
                          GM_STACK_ALIGN);
                vm->status = VM_FAULT_BAD_FRAME;
                break;
            }
            vm->regs[RSP] = bp;
            stack_pop(vm, &vm->regs[RBP]);
            break;
        }
        
        case OP_CALL: {
            uint64_t raw;
            int64_t off;
            if (!vm_read_8byte(vm, &raw)) break;
            if (vm->gm2) {
                gm2_transfer(vm, raw, true);
                break;
            }
            memcpy(&off, &raw, sizeof(off));
            vm_call(vm, off);
            break;
        }

        case OP_RET: {
            Word addr;
            if (!stack_pop(vm, &addr)) break;
            if (vm->gm2) {
                gm2_transfer(vm, addr, false);
                break;
            }
            if (addr >= vm->code_len) {
                LOG_ERROR("RET out of boundaries: target=%" PRIu64
                        ", code_len=%zu", addr, vm->code_len);
                vm->status = VM_FAULT_BAD_IP;
                break;
            }
            vm->ip = (size_t)addr;
            break;
        }
        case OP_PUSH: {
            uint8_t src;
            if (!vm_read_byte(vm, &src)) break;
            if (!stack_push(vm, vm->regs[src])) break;
            break;
        }
        case OP_POP: {
            uint8_t dst;
            if (!vm_read_byte(vm, &dst)) break;
            if (!stack_pop(vm, &vm->regs[dst])) break;
            break;
        }
        case OP_LOAD: {
            uint8_t dst, base;
            uint64_t raw;
            int64_t off;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &base) || !vm_read_8byte(vm, &raw)) break;
            memcpy(&off, &raw, sizeof(off));
            uint64_t addr;
            if (!stack_addr(vm, vm->regs[base], off, &addr)) {
                vm->status = VM_FAULT_BAD_ADDR;
                break;
            }
            vm->regs[dst] = stack_read_u64(vm, addr);
            break;
        }
        case OP_STORE: {
            uint8_t base, src;
            uint64_t raw;
            int64_t off;
            if (!vm_read_byte(vm, &base) || !vm_read_8byte(vm, &raw) || !vm_read_byte(vm, &src)) break;
            memcpy(&off, &raw, sizeof(off));
            uint64_t addr;
            if (!stack_addr(vm, vm->regs[base], off, &addr)) {
                vm->status = VM_FAULT_BAD_ADDR;
                break;
            }
            stack_write_u64(vm, addr, vm->regs[src]);
            break;
        }        
        case OP_NEW_ARRAY: {
            uint8_t  dst;
            uint64_t imm;
            if (!vm_read_byte(vm, &dst) || !vm_read_8byte(vm, &imm)) break;
            int64_t len;
            memcpy(&len, &imm, sizeof(len));
            if (len < 0) break;

            size_t payload_size = (size_t)len * sizeof(Word);
            uint64_t offset = heap_alloc(vm, OBJ_ARRAY, payload_size);
            if (offset == GM_NULL) break;
            Word *elements = (Word*)(vm->mem + offset + sizeof(ObjHeader));
            Word null_val = nb_box_null();
            for (int64_t i = 0; i < len; i++) {
                elements[i] = null_val;
            }
            vm->regs[dst] = nb_box_obj(offset);
            break;
        }
        case OP_NEW_BYTES: {
            uint8_t  dst;
            uint64_t imm;
            if (!vm_read_byte(vm, &dst) || !vm_read_8byte(vm, &imm)) break;
            int64_t len;
            memcpy(&len, &imm, sizeof(len));
            if (len < 0) break;
        
            uint64_t offset = heap_alloc(vm, OBJ_BYTES, (size_t)len);
            if (offset == GM_NULL) break;
            uint8_t *data = vm->mem + offset + sizeof(ObjHeader);
            if (len > 0) {
                memset(data, 0, (size_t)len);
            }
        
            vm->regs[dst] = nb_box_obj(offset);
            break;
        }
        
        case OP_BYTE_GET: {
            uint8_t dst, buf, idx;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &buf) || !vm_read_byte(vm, &idx)) break;
            if (!nb_is_obj(vm->regs[buf]) || !nb_is_int(vm->regs[idx])) {
                vm->status = VM_FAULT_TYPE;
                break;
            }
            uint64_t offset = nb_as_obj(vm->regs[buf]);
            ObjHeader *hdr = (ObjHeader*)(vm->mem + offset);
            int64_t index = nb_as_int(vm->regs[idx]);
            if (hdr->type != OBJ_BYTES) {
                vm->status = VM_FAULT_TYPE;
                break;
            }
            if (index < 0 || index >= hdr->size) {
                vm->status = VM_FAULT_OOB;
                break;
            }
        
            uint8_t *data = vm->mem + offset + sizeof(ObjHeader);
            vm->regs[dst] = nb_box_int(data[index]);
            break;
        }

        case OP_BYTE_SET: {
            uint8_t buf, idx, val;
            if (!vm_read_byte(vm, &buf) || !vm_read_byte(vm, &idx) || !vm_read_byte(vm, &val)) break;
            if (!nb_is_obj(vm->regs[buf]) || !nb_is_int(vm->regs[idx]) || !nb_is_int(vm->regs[val])) {
                vm->status = VM_FAULT_TYPE;
                break;
            }

            uint64_t offset = nb_as_obj(vm->regs[buf]);
            ObjHeader *hdr = (ObjHeader*)(vm->mem + offset);
            int64_t index = nb_as_int(vm->regs[idx]);
            if (hdr->type != OBJ_BYTES) {
                vm->status = VM_FAULT_TYPE;
                break;
            }
            if (index < 0 || index >= hdr->size) {
                vm->status = VM_FAULT_OOB;
                break;
            }
        
            uint8_t *data = vm->mem + offset + sizeof(ObjHeader);
            data[idx] = (uint8_t)(nb_as_int(vm->regs[val]) & 0xFF);
            break;
        }
        
        case OP_ARR_GET: {
            uint8_t dst, arr, idx; 
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &arr) || !vm_read_byte(vm, &idx)) break;
            if (!nb_is_obj(vm->regs[arr]) || !nb_is_int(vm->regs[idx])) {
                vm->status = VM_FAULT_TYPE;
                break;
            }
            uint64_t offset = nb_as_obj(vm->regs[arr]);
            ObjHeader *hdr = (ObjHeader*)(vm->mem + offset);
            int64_t index = nb_as_int(vm->regs[idx]);
            if (hdr->type != OBJ_ARRAY) {
                vm->status = VM_FAULT_TYPE;
                break;
            }
            if (index < 0 || (size_t)index >= hdr->size / sizeof(Word)) {
                vm->status = VM_FAULT_OOB;
                break;
            }
        
            Word *elements = (Word*)(vm->mem + offset + sizeof(ObjHeader));
            vm->regs[dst] = elements[index];
            break;
        }

       case OP_ARR_SET: {
           uint8_t arr, idx, val;
           if (!vm_read_byte(vm, &arr) || !vm_read_byte(vm, &idx) || !vm_read_byte(vm, &val)) break;
           if (!nb_is_obj(vm->regs[arr]) || !nb_is_int(vm->regs[idx])) {
               vm->status = VM_FAULT_TYPE;
               break;
           }
           uint64_t offset = nb_as_obj(vm->regs[arr]);
           ObjHeader *hdr = (ObjHeader *)(vm->mem + offset);
           int64_t index = nb_as_int(vm->regs[idx]);
           if (hdr->type != OBJ_ARRAY) {
               vm->status = VM_FAULT_TYPE;
               break;
           }
           if (index < 0 || (size_t)index >= hdr->size / sizeof(Word)) {
               vm->status = VM_FAULT_OOB;
               break;
           }
       
           Word *elements = (Word *)(vm->mem + offset + sizeof(ObjHeader));
           elements[index] = vm->regs[val];
           break;
       }

       case OP_ARR_LEN: {
           uint8_t dst, arr;
           if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &arr)) break;
           if (!nb_is_obj(vm->regs[arr])) {
               vm->status = VM_FAULT_TYPE;
               break;
           }
       
           uint64_t offset = nb_as_obj(vm->regs[arr]);
           ObjHeader *hdr = (ObjHeader*)(vm->mem + offset);
       
           if (hdr->type != OBJ_ARRAY) {
               vm->status = VM_FAULT_TYPE;
               break;
           }
       
           size_t len = hdr->size / sizeof(Word);
           vm->regs[dst] = nb_box_int((int64_t)len);
           break;
       }

        case OP_GC_COLLECT: {
            gc_collect(vm);
            break;
        }

        case OP_LOAD_ADDR: {
            uint8_t  dst;
            uint64_t imm;
            if (!vm_read_byte(vm, &dst) || !vm_read_8byte(vm, &imm)) break;
            int64_t addr;
            if (vm->gm2) {
                if (!gm2_data_address(vm, imm, &addr)) {
                    vm->status = VM_FAULT_BAD_ADDR;
                    break;
                }
            } else {
                memcpy(&addr, &imm, sizeof(addr));
            }
            vm->regs[dst] = nb_box_int(addr);
            break;
        }

        case OP_DATA_GET: {
            uint8_t dst, addr_reg, idx_reg;
            if (!vm_read_byte(vm, &dst) || !vm_read_byte(vm, &addr_reg) || !vm_read_byte(vm, &idx_reg)) break;
            if (!nb_is_int(vm->regs[addr_reg]) || !nb_is_int(vm->regs[idx_reg])) {
                vm->status = VM_FAULT_TYPE;
                break;
            }

            size_t offset, end;
            int64_t addr = nb_as_int(vm->regs[addr_reg]);
            int64_t idx  = nb_as_int(vm->regs[idx_reg]);
            if (!vm_data_offset(vm, addr, &offset, &end) || idx < 0
                    || (uint64_t)idx >= end - offset) {
                vm->status = VM_FAULT_OOB;
                break;
            }

            vm->regs[dst] = nb_box_int(vm->data[offset + (uint64_t)idx]);
            break;
        }

        case OP_PRINT_STR: {
            uint8_t addr_reg;
            if (!vm_read_byte(vm, &addr_reg)) break;
            if (!nb_is_int(vm->regs[addr_reg])) {
                vm->status = VM_FAULT_TYPE;
                break;
            }

            size_t offset, end;
            if (!vm_data_offset(vm, nb_as_int(vm->regs[addr_reg]), &offset, &end)) {
                vm->status = VM_FAULT_OOB;
                break;
            }

            while (offset < end && vm->data[offset] != 0) {
                putchar(vm->data[offset++]);
            }
            putchar('\n');
            break;
        }

        default: {
            LOG_ERROR("Unknown opcode 0x%02X at IP %zu", opcode, vm->ip - 1);
            vm->status = VM_FAULT_BAD_OP;
            break;
        }
    }
}
