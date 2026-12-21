// Copyright (c) 2026 Tobias Erichsen
// SPDX-License-Identifier: MIT
// Fab ez80 0.9.2, MOS boundary at RST.LIL. No game or libc replacement.
include!("ram.rs");
use std::collections::BTreeMap;
fn string(m: &Ram, p: u32) -> String {
    let s = &m.0[p as usize..];
    String::from_utf8(s[..s.iter().position(|&x| x == 0).unwrap()].to_vec()).unwrap()
}
fn main() {
    let mut args = std::env::args().skip(1);
    let path = std::path::PathBuf::from(args.next().unwrap());
    let bin = std::fs::read(&path).unwrap();
    let map = std::fs::read_to_string(path.with_extension("map")).unwrap();
    let mut sym = BTreeMap::new();
    for l in map.lines() {
        let t: Vec<_> = l.split_whitespace().collect();
        if t.len() >= 2 && t[0].starts_with("0x") {
            sym.insert(t[1], u32::from_str_radix(&t[0][2..], 16).unwrap());
        }
    }
    assert_eq!(&bin[64..69], b"MOS\0\x01");
    let mut m = Ram(vec![0; 16777216]);
    m.0[0x40000..0x40000 + bin.len()].copy_from_slice(&bin);
    m.0[sym["bss_start"] as usize..sym["bss_end"] as usize].fill(0xa5);
    let top = sym["__stack"];
    let mos = 0xf0000;
    let parm = 0xe0000;
    for arg in args {
        let (fault, cmd) = arg.split_once(':').unwrap();
        let mut c = Cpu::new();
        c.state.reg.adl = true;
        c.state.reg.madl = true;
        let saved = [
            (IX, 0x765432),
            (IY, 0xabcdef),
            (BC, 0x123456),
            (DE, 0x321456),
            (AF, 0x7890),
        ];
        for (reg, v) in saved {
            c.state.reg.set24(reg, v);
        }
        c.state.reg.set24(SP, mos);
        c.state.set_pc(0x40000);
        c.state.reg.set24(HL, parm);
        m._poke24(mos, 0x123);
        for (i, b) in cmd.bytes().chain([0]).enumerate() {
            m.poke(parm + i as u32, b);
        }
        let mut events = vec![];
        let mut term = vec![];
        let mut files = BTreeMap::from([
            ("in".to_string(), b"I\r\nX".to_vec()),
            ("out".to_string(), b"old".to_vec()),
        ]);
        let mut handles: BTreeMap<u8, (String, usize)> = BTreeMap::new();
        let mut stack = [0; 3];
        let mut phase = 0;
        let mut calls = 0;
        let mut inject = None;
        let mut ix = 0;
        let mut entry = 0;
        loop {
            let pc = c.state.pc();
            let r = &mut c.state.reg;
            let sp = r.get24(SP);
            if pc == 0x123 {
                assert_eq!(sp, mos + 3);
                assert_eq!(r.get24(HL), 0);
                for (reg, v) in saved {
                    assert_eq!(r.get24(reg), v, "{reg:?}");
                }
                break;
            }
            calls += 1;
            assert!(
                (0x40000..sym["bss_start"]).contains(&pc) && calls < 2_000_000,
                "{cmd} pc={pc:x} sp={sp:x}"
            );
            if sp <= top {
                assert!(sp > sym["bss_end"]);
                stack[phase] = stack[phase].max(top - sp);
            }
            if pc == sym["__stdio_init"] {
                assert!(m.0[sym["bss_start"] as usize..sym["bss_end"] as usize]
                    .iter()
                    .all(|&x| x == 0));
            }
            if pc == sym["___arg_processing"] {
                for (k, v) in [("_stdin", 128), ("_stdout", 129), ("_stderr", 130)] {
                    assert_eq!(m.peek(sym[k]), v);
                }
            }
            if pc == sym["_main"] {
                phase = 1;
                entry = sp;
                ix = r.get24(IX);
                assert_eq!(m._peek24(sym["_sys_vars"]), 0xd0000);
                let argc = m._peek24(sp + 3);
                assert!((1..=16).contains(&argc));
                let argv = m._peek24(sp + 6);
                let a: Vec<_> = (0..argc)
                    .map(|i| string(&m, m._peek24(argv + 3 * i)))
                    .collect();
                assert_eq!(a[0], path.file_name().unwrap().to_str().unwrap());
                events.push(format!("main:{}", a[1..].join(",")));
            }
            if pc == sym["___exithl"] {
                assert_eq!(sp, entry + 3);
                assert_eq!(r.get24(IX), ix);
            }
            if pc == sym["_exit"] {
                phase = 2;
                let status = m._peek24(sp + 3);
                events.push(format!("exit:{status}"));
            }
            if pc == sym["__Exit"] {
                phase = 2;
                events.push(format!("end:{}", m._peek24(sp + 3)));
            }
            if pc == sym["_atexit"] {
                events.push("reg".to_string());
            }
            if pc == sym["___close_redir_files"] {
                events.push("cleanup".to_string());
            }
            if pc == sym["_fflush"] || pc == sym["_fclose"] {
                let fd = m.peek(m._peek24(sp + 3));
                let kind = if pc == sym["_fflush"] {
                    "flush"
                } else {
                    "close"
                };
                events.push(format!("{kind}:{fd}"));
                if fault == kind && fd < 128 && !events.iter().any(|e| e == "fault") {
                    inject = Some((m._peek24(sp), sp + 3));
                }
            }
            if inject == Some((pc, sp)) {
                events.push("fault".to_string());
                r.set24(HL, 0xffffff);
                inject = None;
            }
            if m.peek(pc) == 0x5b && matches!(m.peek(pc + 1), 0xcf | 0xd7) {
                let a = r.get8(Reg8::A);
                let fd = r.get8(Reg8::C);
                if m.peek(pc + 1) == 0xd7 {
                    term.push(a);
                } else {
                    match a {
                        8 => r.set24(IX, 0xd0000),
                        10 => {
                            let n = string(&m, r.get24(HL));
                            events.push(format!("open:{n}:{fd}"));
                            assert!(matches!(fd, 1 | 10 | 50));
                            if n == "bad" || n.is_empty() || (fd == 1 && !files.contains_key(&n)) {
                                r.set8(Reg8::A, 0);
                            } else {
                                let h = (1..=8).find(|h| !handles.contains_key(h)).unwrap();
                                let buf = files.entry(n.clone()).or_default();
                                if fd == 10 {
                                    buf.clear();
                                }
                                handles.insert(h, (n, 0));
                                r.set8(Reg8::A, h);
                            }
                        }
                        11 => {
                            assert!(handles.remove(&fd).is_some(), "bad close {fd} {events:?}");
                            r.set8(Reg8::A, handles.len() as u8);
                        }
                        13 => {
                            let (n, pos) = handles.get_mut(&fd).unwrap();
                            let buf = files.get_mut(n).unwrap();
                            if *pos == buf.len() {
                                buf.push(0);
                            }
                            buf[*pos] = r.get8(Reg8::B);
                            *pos += 1;
                        }
                        14 => {
                            let (n, pos) = &handles[&fd];
                            r.set8(Reg8::A, (*pos >= files[n].len()) as u8);
                        }
                        25 => {
                            let n = &handles[&fd].0;
                            m._poke24(0xd2000 + 11, files[n].len() as u32);
                            r.set24(HL, 0xd2000);
                        }
                        26 => {
                            assert_eq!(r.get24(DE), 1);
                            let (n, pos) = handles.get_mut(&fd).unwrap();
                            if let Some(b) = files[n].get(*pos) {
                                m.poke(r.get24(HL), *b);
                                *pos += 1;
                            } else {
                                r.set24(DE, 0);
                            }
                        }
                        28 => {
                            let pos = r.get24(HL);
                            events.push(format!("seek:{pos}"));
                            handles.get_mut(&fd).unwrap().1 = pos as usize;
                            r.set8(Reg8::A, 0);
                        }
                        _ => panic!("MOS {a} at {pc:x}"),
                    }
                }
                c.state.set_pc(pc + 2);
            } else {
                c.execute_instruction(&mut m);
            }
        }
        assert!(handles.is_empty(), "{events:?}");
        assert!(inject.is_none());
        println!("{}\t{:?}\t{:?}\t{:?}", events.join(" "), term, files, stack);
    }
}
