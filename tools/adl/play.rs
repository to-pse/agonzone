// SPDX-License-Identifier: GPL-3.0-or-later
include!("ram.rs");
include!(env!("ADL_SYMBOLS"));

fn main() {
    let args: Vec<_> = std::env::args().collect();
    let data = std::fs::read(&args[1]).unwrap();
    let test = &args[2];
    let mut opts = vec!["az", "--auto=full", "--seed=42", "--aspect=16:9"];
    let report = test.starts_with("short");
    if report {
        opts.push("--report");
    } else if test.contains("stats") {
        opts.push("--statistics");
    }
    if test.contains("diag") {
        opts.push("--diag");
    }
    let mut m = Ram(vec![0; 16777216]);
    m.0[0x40000..0x40000 + data.len()].copy_from_slice(&data);
    // main is entered without crt0. The measured transport reads MOS RAM.
    m._poke24(sym::sys_vars, 0xb0100);
    let mut c = Cpu::new();
    let sp0 = 0xafbd0;
    c.state.reg.adl = true;
    c.state.reg.madl = true;
    c.state.reg.set24(SP, sp0);
    c.state.set_pc(sym::main);
    c.state.reg.set24(IX, 0xafea3);
    m._poke24(sp0, 0x111);
    m._poke24(sp0 + 3, opts.len() as u32);
    m._poke24(sp0 + 6, 0xb0300);
    for (i, s) in opts.iter().enumerate() {
        let a = 0xb0400 + i * 50;
        m._poke24(0xb0300 + 3 * i as u32, a as u32);
        m.0[a..a + s.len()].copy_from_slice(s.as_bytes());
    }
    let mut ticks = 0;
    let mut f = 0;
    let mut ins = 0u64;
    let mut prev = 0;
    let mut all = Vec::<u8>::new();
    let mut cursor = 0;
    let mut mode_step = 0;
    let modes: [&[u8]; 5] = [&[22,129], &[23,0,192,0], &[23,1,0], &[22,0], &[23,1,1]];
    let mut len = [0u32; 256];
    if test.contains("direct") {
        len[80] = 2;
    }
    let mut st = 0;
    let mut setup = 0;
    let mut total = 0;
    let mut poll = 0;
    let mut audio = Vec::new();
    let mut max = 0;
    let mut sim = 0;
    let mut simret = 0;
    let mut n = 0;
    let mut wire = 0;
    let mut out = Vec::<u8>::new();
    let mut size = 0;
    let mut stat = 0;
    let target = if report { 10 } else { 902 };
    loop {
        let pc = c.state.pc();
        let r = &mut c.state.reg;
        let sp = r.get24(SP);
        if pc == 0x111 {
            assert!(report && f > target, "early return");
            break;
        }
        if pc == sym::battle_play {
            simret = m._peek24(sp);
            n += m._peek24(sp + 18);
        }
        if pc == simret {
            simret = 0;
        }
        if f > 0 {
            st = st.max(sp0 - sp);
            if simret != 0 {
                sim = sim.max(sp0 - sp);
            }
        } else {
            setup = setup.max(sp0 - sp);
        }
        let mut result = 0;
        match pc {
            sym::putchar_arg_processing => out.push(m.peek(sp + 3)),
            sym::ffs_stat => {
                stat += 1;
                if size == 0 {
                    result = if stat == 1 { 0 } else { 4 };
                } else {
                    let a = m._peek24(sp + 3);
                    m._poke24(a, size);
                    m.poke(a + 3, 0);
                }
            }
            sym::mos_fopen => result = 1,
            sym::mos_fwrite => {
                let a = m._peek24(sp + 6) as usize;
                result = m._peek24(sp + 9);
                size += result;
                out.extend_from_slice(&m.0[a..a + result as usize]);
            }
            sym::mos_fclose => {}
            sym::hs_load
            | sym::vdp_define_colour
            | sym::resetJoysticks => {}
            sym::mos_getkbmap => result = 0xb0200, // live, all keys released
            sym::getJoystickButtons => result = 65535,
            sym::mos_sysvars => result = 0xb0100,
            sym::vdp_getKeyCode => {
                if f > 2 {
                    total += ins;
                    max = max.max(ins);
                }
                if f == target {
                    if !report {
                        break;
                    }
                    result = 81; // Q: let the game finish and write the session report.
                }
                f += 1;
                ticks += 8;
                m._poke24(0xb0100, ticks);
                m.poke(0xb0103, (ticks >> 24) as u8);
                ins = 0;
            }
            sym::mos_puts => {
                let a = m._peek24(sp + 3) as usize;
                let size = m._peek24(sp + 6) as usize;
                let b = &m.0[a..a + size];
                if mode_step < 3 || mode_step == 4 || b.first() == Some(&22) {
                    assert_eq!(b, modes[mode_step]);
                    mode_step += 1;
                }
                if f > 0 {
                    all.extend_from_slice(b);
                    wire += size;
                }
                if size == 4 && b[2] == 128 {
                    m.poke(0xb0137, b[3]);
                    poll += 1;
                } else if b == [23, 0, 0x82] {
                    m.poke(0xb0107, (cursor % 80) as u8);
                    m.poke(0xb0108, (cursor / 80) as u8);
                    m.poke(0xb0104, m.peek(0xb0104) | 1);
                } else if b == [30] {
                    cursor = 0;
                } else if b == [23, 0, 0x84, 0, 0, 0, 0] {
                    m.poke(0xb0104, m.peek(0xb0104) | 4);
                } else if b.starts_with(&[23, 0, 133]) {
                    audio.extend_from_slice(b);
                    let k = b[3];
                    m.poke(0xb0104, 8);
                    m.poke(0xb010d, k);
                    m.poke(0xb010e, 1);
                } else if b.starts_with(&[30, 23, 0, 155]) {
                    cursor = len[b[4] as usize];
                } else if size >= 6 && b.starts_with(&[23, 0, 160]) {
                    let id = b[3] as usize;
                    match b[5] {
                        3 => len[id] = 1,
                        2 => {
                            len[id] = if size > 13 {
                                b[12] as u32 + 256 * b[13] as u32
                            } else {
                                0
                            }
                        }
                        25 => {
                            len[id] = 0;
                            for j in (6..size - 2).step_by(2) {
                                len[id] += len[b[j] as usize];
                            }
                        }
                        _ => {}
                    }
                }
            }
            _ => {
                assert!(
                    (0x40000..0xa0000).contains(&pc) && ins < 4000000,
                    "frame {f} pc {pc:x} prev {prev:x} cost {ins} gp {poll}"
                );
                ins += 1;
                prev = pc;
                c.execute_instruction(&mut m);
                continue;
            }
        }
        r.set24(HL, result);
        r.set8(Reg8::E, 0);
        r.set8(Reg8::A, result as u8);
        r.set24(SP, sp + 3);
        c.state.set_pc(m._peek24(sp));
    }
    assert_eq!(mode_step, if report { 5 } else { 3 });
    println!("frames {f} steps {n} gp {poll} wire {wire} audio {} total {total} max {max} stack setup {setup} play {st} sim {sim}", audio.len());
    std::fs::write(&args[4], audio).unwrap();
    if report {
        assert!(out.windows(8).any(|s| s == b"-001.csv") && size > 0);
        std::fs::write(&args[3], out).unwrap();
    } else {
        assert_eq!((n, poll), (3600, 902));
        std::fs::write(&args[3], all).unwrap();
    }
}
