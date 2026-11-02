// SPDX-License-Identifier: BSD-3-Clause
#include "cpu/i960/i960.h"
#include "hw/model2_area_timing.h"
#include "core/archive.h"
#include <array>
#include <bit>
#include <cstdio>
#include <cfenv>
#include <cmath>
#include <limits>
#include <cstring>
#include <stdexcept>
#include <vector>
using namespace sm2;
namespace {
void check(bool value,const char* text) {if(!value)throw std::runtime_error(text);}
struct Memory : cpu::Bus {
    std::array<u8,8192> data{};
    cpu::i960::I960* processor=nullptr;
    s32 waits=0;
    unsigned accesses=0;
    unsigned fetches=0;
    bool stop_on_write=false;
    bool stable_reads=false;
    bool read_stable(u32 a) const override { return stable_reads && a>=4096; }
    u8 read8(u32 a) override {return data.at(a);}
    u16 read16(u32 a) override {u16 v;std::memcpy(&v,&data.at(a),2);return v;}
    u32 read32(u32 a) override {
        if(processor && a>=4096) {processor->add_wait_cycles(waits);++accesses;}
        u32 v;std::memcpy(&v,&data.at(a),4);return v;
    }
    u32 fetch32(u32 a) override {++fetches;u32 v;std::memcpy(&v,&data.at(a),4);return v;}
    void write8(u32 a,u8 v) override {data.at(a)=v;}
    void write16(u32 a,u16 v) override {std::memcpy(&data.at(a),&v,2);}
    void write32(u32 a,u32 v) override {
        std::memcpy(&data.at(a),&v,4);
        if(stop_on_write && a==4096 && processor) processor->end_slice();
    }
};
struct Program {
    Memory memory;
    cpu::i960::I960 cpu{memory};
    u32 next=256;
    Program() {memory.write32(4,64);memory.write32(12,256);memory.write32(88,2048);cpu.reset();memory.processor=&cpu;}
    void instruction(u32 op) {memory.write32(next,op);next+=4;}
    void constant(unsigned reg,u32 value) {instruction(0x8c003000u|(reg<<19));instruction(value);}
    void execute() {
        // Each run retires one complete instruction, including its wait cost.
        while(cpu.ip()<next) {cpu.run(1);check(!cpu.faulted(),"Synthetic i960 program must not fault");}
    }
};
u32 regop(unsigned major,unsigned minor,unsigned dst,unsigned src1,unsigned src2=0) {
    return (major<<24)|(minor<<7)|(dst<<19)|(src2<<14)|src1;
}
}
int main() {
    try {
        {
            Program p;
            p.constant(16,123);
            p.instruction(0x92803000);p.instruction(4096); // st g0, absolute address
            p.constant(17,456);
            p.memory.stop_on_write=true;
            const s32 used=p.cpu.run(1000);
            check(used>0 && used<1000 && p.memory.read32(4096)==123,
                  "A bus write ends the current CPU slice after its instruction");
            check(p.cpu.reg(17)==0 && p.cpu.ip()==272,
                  "The following instruction waits for the next slice");
            p.execute();
            check(p.cpu.reg(17)==456,"The CPU resumes at the next instruction");
        }
        {
            Program fast, slow;
            for (Program* p : {&fast, &slow}) {
                p->memory.stable_reads = p == &fast;
                p->instruction(0x90803000); p->instruction(4096); // ld absolute, g0
                p->instruction(regop(0x59,0,17,1,17)|0x800); // addo 1,g1,g1
                p->instruction(0x08fffff4); // branch relative to its instruction address
            }
            for (const s32 slice : {1000, 37, 4096, 7}) {
                fast.memory.write32(4096,static_cast<u32>(slice));
                slow.memory.write32(4096,static_cast<u32>(slice));
                check(fast.cpu.run(slice)==slow.cpu.run(slice), "Spin skip preserves consumed cycles");
                check(fast.cpu.ip()==slow.cpu.ip() && fast.cpu.instructions()==slow.cpu.instructions(),
                      "Spin skip preserves PC and retired instruction count");
                for (int r=0;r<32;++r) check(fast.cpu.reg(r)==slow.cpu.reg(r), "Spin skip preserves every register");
            }
            check(fast.memory.accesses < slow.memory.accesses/4, "Stable polling executes fewer actual reads");
            // Installing a trace after a loop was optimized must observe every instruction.
            unsigned traced=0;
            fast.cpu.set_trace_hook([](void* context,u32,u32) { ++*static_cast<unsigned*>(context); },&traced);
            const u64 previous=fast.cpu.instructions(); fast.cpu.run(1000);
            check(traced==fast.cpu.instructions()-previous, "Tracing disables existing loop acceleration");
            std::vector<u8> state; Archive save(state); fast.cpu.serialize(save);
            Archive load(state.data(),state.size());fast.cpu.serialize(load);
            check(!load.failed(), "Transient spin caches add no serialized fields");
            fast.cpu.reset(); slow.cpu.reset();
            check(fast.cpu.run(1000)==slow.cpu.run(1000), "Reset clears spin timing and analysis");
        }
        for(unsigned bytes : {0u,3u,4u,7u,8u}) {
            Program p;p.constant(16,123);
            p.cpu.bind_fetch_window(0,256,p.memory.data.data()+256,bytes,8);
            p.execute();
            check(p.cpu.reg(16)==123,"Bounded instruction and operand fetches retain their values");
            check(p.memory.fetches==(bytes<4?2u:bytes<8?1u:0u),
                  "Incomplete words fall back to the bus at the fetch-window boundary");
        }
        {
            Program p;p.constant(16,123);
            p.cpu.bind_fetch_window(0,256,p.memory.data.data()+256,8,4);
            p.execute();
            check(p.memory.fetches==1,"Address window limits apply even with a larger backing buffer");
        }
        {
            Program p;p.constant(16,123);
            p.cpu.bind_fetch_window(0,256,p.memory.data.data()+256,4,4);
            p.cpu.bind_fetch_window(1,260,p.memory.data.data()+260,4,4);
            std::vector<u8> saved;Archive save(saved);p.cpu.serialize(save);
            p.execute();
            check(p.cpu.reg(16)==123 && p.memory.fetches==0,"Both instruction-fetch windows are active");
            // Restore into a different CPU and backing allocation: saved host
            // pointers must not replace the bindings supplied by its machine.
            Program restored;restored.constant(16,456);
            restored.cpu.bind_fetch_window(0,256,restored.memory.data.data()+256,8,8);
            Archive load(saved.data(),saved.size());restored.cpu.serialize(load);
            check(!load.failed(),"Fetch bindings add no serialized CPU fields");
            restored.execute();
            check(restored.cpu.reg(16)==456 && restored.memory.fetches==0,
                  "State restore retains the destination machine's live fetch bindings");
            restored.memory.write32(260,789);restored.cpu.reset();restored.execute();
            check(restored.cpu.reg(16)==789 && restored.memory.fetches==0,
                  "Reset retains fetch bindings and work-RAM writes are immediately visible");
            restored.cpu.bind_fetch_window(0,256,nullptr,8,8);
            restored.cpu.reset();restored.execute();
            check(restored.memory.fetches==2,"Unbinding a window restores bus fetches");
        }
        {
            struct HostRoundingGuard {
                int original = std::fegetround();
                ~HostRoundingGuard() { (void)std::fesetround(original); }
            } guard;
            // Execute the real opcodes, including modac to select each guest
            // mode. Only roundrl takes a register pair as its real input;
            // cvtril takes a single real input and produces a 64-bit integer.
            const auto rounded = [](unsigned op, unsigned mode, double value) {
                Program p;
                p.constant(24, 0xc0000000u); p.constant(25, mode << 30);
                p.instruction(regop(0x64, 5, 26, 24, 25));
                if (op == 1) {
                    const u64 bits = std::bit_cast<u64>(value);
                    p.constant(16, u32(bits)); p.constant(17, u32(bits >> 32));
                } else p.constant(16, std::bit_cast<u32>(float(value)));
                const unsigned major[] = {0x68, 0x69, 0x6c, 0x6c};
                const unsigned minor[] = {0xb, 0xb, 0, 1};
                p.instruction(regop(major[op], minor[op], 20, 16));
                p.execute();
                return u64(p.cpu.reg(20)) | (u64(p.cpu.reg(21)) << 32);
            };
            struct RoundingCase { double value; std::array<double, 4> expected; };
            const RoundingCase cases[] = {
                {0.0, {0.0, 0.0, 0.0, 0.0}},
                {-0.0, {-0.0, -0.0, -0.0, -0.0}},
                {0.5, {0.0, 0.0, 1.0, 0.0}},
                {-0.5, {-0.0, -1.0, -0.0, -0.0}},
                {2.5, {2.0, 2.0, 3.0, 2.0}},
                {3.5, {4.0, 3.0, 4.0, 3.0}},
                {-2.5, {-2.0, -3.0, -2.0, -2.0}},
                {-3.5, {-4.0, -4.0, -3.0, -3.0}},
                {0.25, {0.0, 0.0, 1.0, 0.0}},
                {-0.25, {-0.0, -1.0, -0.0, -0.0}},
                {10922.5, {10922.0, 10922.0, 10923.0, 10922.0}},
                {68840.5, {68840.0, 68840.0, 68841.0, 68840.0}},
            };
            unsigned tested = 0;
            for (int host : {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO}) {
                check(std::fesetround(host) == 0, "Host rounding mode is available");
                for (unsigned mode = 0; mode < 4; ++mode) {
                    for (unsigned op = 0; op < 4; ++op) {
                        for (const auto& item : cases) {
                            const u64 result = rounded(op, mode, item.value);
                            const double expected = item.expected[mode];
                            u64 bits;
                            if (op == 0) bits = std::bit_cast<u32>(float(expected));
                            else if (op == 1) bits = std::bit_cast<u64>(expected);
                            else if (op == 2) bits = u32(s32(expected));
                            else bits = std::bit_cast<u64>(s64(expected));
                            if (result != bits) std::fprintf(stderr,
                                "round mismatch: op=%u guest=%u host=%d input=%a got=%016llx expected=%016llx\n",
                                op,mode,host,item.value,static_cast<unsigned long long>(result),static_cast<unsigned long long>(bits));
                            check(result == bits, "All four opcodes honor the guest mode, including signed zero and Intel ties");
                            check(std::fegetround() == host, "i960 rounding must not change the host/frontend rounding mode");
                            ++tested;
                        }
                    }
                    // Non-finite real-to-integer conversion is outside this
                    // change; test non-finites only on the real-result opcodes.
                    for (unsigned op : {0u, 1u}) for (double value : {
                        std::numeric_limits<double>::infinity(),
                        -std::numeric_limits<double>::infinity(),
                        std::numeric_limits<double>::quiet_NaN()}) {
                        const u64 bits = rounded(op, mode, value);
                        const double actual = op ? std::bit_cast<double>(bits)
                            : double(std::bit_cast<float>(u32(bits)));
                        check(std::isnan(value) ? std::isnan(actual) : actual == value,
                              "roundr/roundrl preserve infinities and NaN");
                        check(std::fegetround() == host, "Non-finite rounding leaves the host mode unchanged");
                        ++tested;
                    }
                    for (double value : {4503599627370497.0, -4503599627370497.0,
                                         std::numeric_limits<double>::max()}) {
                        check(rounded(1, mode, value) == std::bit_cast<u64>(value),
                              "Large integral doubles pass through roundrl without loss");
                        ++tested;
                    }
                }
            }
            std::printf("i960 rounding: %u opcode cases, all guest/host modes passed\n", tested);
        }
        for(unsigned carry : {0u,2u}) {
            Program p;p.constant(16,7);p.constant(17,10);
            p.instruction(regop(0x64,5,20,7,carry)|0x1800); // modac literal mask/value
            p.instruction(regop(0x5b,2,18,16,17));p.execute();
            check(p.cpu.reg(18)==(carry?3u:2u),"subc includes inverted borrow correctly");
            check((p.cpu.ac()&7)==2,"subc sets the carry and clears other condition bits");
        }
        for(unsigned encoding : {1u,9u}) {
            Program p;
            // movre literal 1.0 -> fp0 -> three integer registers -> fp1.
            p.instruction(regop(0x6e,encoding,0,0x16)|0x2800);
            p.instruction(regop(0x6e,encoding,16,0)|0x0800);
            p.instruction(regop(0x6e,encoding,1,16)|0x2000);
            p.instruction(regop(0x6c,0,20,1)|0x0800);p.execute();
            check(p.cpu.reg(16)==0 && p.cpu.reg(17)==0x80000000 && p.cpu.reg(18)==0x3fff,
                  "movre uses the Intel 80-bit extended register image");
            check(p.cpu.reg(20)==1,"Both movre encodings restore the floating-point register");
        }
        {
            Program p;p.constant(16,u32(-50000));p.constant(17,100000);
            p.instruction(regop(0x74,9,18,16,17));p.execute();
            check(p.cpu.reg(18)==0,"modi handles operands whose product would overflow");
        }
        std::array<u8,0x38> regs{};
        for(auto [address,offset] : std::array<std::pair<u32,unsigned>,10>{{
            {0,0},{0x500000,8},{0x900000,4},{0x1800000,0x1c},{0x1a00000,0x20},
            {0x1c00000,0x24},{0x1c80000,0x28},{0x1d00000,0x2c},{0x1d80000,0x30},{0x2000000,0x34}}}) {
            regs.fill(0);regs[offset]=0x10;
            check(hw::area_wait_cycles(address,regs)==12,"Each programmed memory area charges four waits");
            regs[offset]|=0x40;
            check(hw::area_wait_cycles(address,regs)==0,"DRAM accesses bypass programmed area waits");
        }
        for(auto [setting,cycles] : std::array<std::pair<u8,s32>,7>{{{1,0},{2,3},{4,6},{8,9},{16,12},{32,0},{0,0}}}) {
            regs.fill(setting);check(hw::area_wait_cycles(0,regs)==cycles,"Wait codes match Sega's table");
        }
        check(hw::area_wait_cycles(0x1000000,regs)==0,"Tile waits use their separate device path");
        check(hw::area_wait_cycles(0x2000000,{})==0,"Short register image is safe");
        auto retired=[](s32 waits) {
            Program p;p.memory.waits=waits;p.memory.write32(4096,123);
            p.instruction(0x90803000);p.instruction(4096); // ld absolute -> g0
            p.instruction(0x08fffff8); // branch to the load
            p.cpu.run(1000);check(!p.cpu.faulted() && p.memory.accesses>0,"Load loop executes");
            return p.cpu.instructions();
        };
        check(retired(12)<retired(0),"Bus wait cycles reduce retired instructions without charging fetches");
        std::puts("i960 fetch, opcode, rounding and area timing checks passed");return 0;
    } catch(const std::exception& e) {std::fprintf(stderr,"i960 check failed: %s\n",e.what());return 1;}
}
