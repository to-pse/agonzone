// SPDX-License-Identifier: GPL-3.0-or-later
// Mixed 24/32-bit varargs, including the argument after %lu.
include!("ram.rs");
include!(env!("ADL_SYMBOLS"));

const EXPECTED: &[u8] = b"-2147483648 4294967295 -8388608 16777215 0A Z 305419896 -1          1 %";
const FIELD: &[u8] = b"%ld %lu %d %u %02X %c %lu %ld %10lu %%\0";

fn main() {
    let data = std::fs::read(std::env::args().nth(1).unwrap()).unwrap();
    for limit in [None, Some(0), Some(1), Some(10), Some(71), Some(72)] {
        let mut m = Ram(vec![0; 16777216]);
        m.0[0x40000..0x40000 + data.len()].copy_from_slice(&data);
        let mut c = Cpu::new();
        let sp = 0xafbd0;
        c.state.reg.adl = true;
        c.state.reg.madl = true;
        c.state.reg.set24(SP, sp);
        c.state.reg.set24(IX, 0xafea3);
        m._poke24(sp, 0x111);
        let mut slot = sp + 3;
        if let Some(size) = limit {
            c.state.set_pc(sym::snprintf);
            m._poke24(slot, if size == 0 { 0 } else { 0xb0900 });
            m._poke24(slot + 3, size as u32);
            m.0[0xb0900..0xb0a00].fill(0xa5);
            slot += 6;
        } else {
            c.state.set_pc(sym::printf);
        }
        m.0[0xb0800..0xb0800 + FIELD.len()].copy_from_slice(FIELD);
        for x in [
            0xb0800, 0, 128, 0xffffff, 255, 0x800000, 0xffffff, 10, 90, 0x345678, 0x12, 0xffffff,
            255, 1, 0,
        ] {
            m._poke24(slot, x);
            slot += 3;
        }
        let mut out = Vec::new();
        for _ in 0..4_000_000 {
            let pc = c.state.pc();
            if pc == 0x111 {
                break;
            }
            if pc == sym::putchar_arg_processing {
                let sp = c.state.reg.get24(SP);
                out.push(m.peek(sp + 3));
                c.state.reg.set24(HL, 0);
                c.state.reg.set8(Reg8::E, 0);
                c.state.reg.set8(Reg8::A, 0);
                c.state.reg.set24(SP, sp + 3);
                c.state.set_pc(m._peek24(sp));
            } else {
                assert!((0x40000..0xa0000).contains(&pc));
                c.execute_instruction(&mut m);
            }
        }
        assert_eq!(c.state.pc(), 0x111);
        assert_eq!(c.state.reg.get24(HL), EXPECTED.len() as u32);
        if let Some(size) = limit {
            assert_eq!(m.0[0xb0900 + size], 0xa5);
            if size > 0 {
                let k = EXPECTED.len().min(size - 1);
                assert_eq!(&m.0[0xb0900..0xb0900 + k], &EXPECTED[..k]);
                assert_eq!(m.0[0xb0900 + k], 0);
            }
        } else {
            assert_eq!(out, EXPECTED);
        }
    }
    println!("printf and bounded snprintf OK");
}
