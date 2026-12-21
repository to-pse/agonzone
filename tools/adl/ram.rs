// Copyright (c) 2026 Tobias Erichsen
// SPDX-License-Identifier: MIT
use ez80::Reg16::*;
use ez80::*;

struct Ram(Vec<u8>);
impl Machine for Ram {
    fn peek(&self, a: u32) -> u8 {
        self.0[a as usize]
    }
    fn poke(&mut self, a: u32, v: u8) {
        self.0[a as usize] = v
    }
    fn port_in(&mut self, _: u16) -> u8 {
        panic!("unexpected port read")
    }
    fn port_out(&mut self, _: u16, _: u8) {
        panic!("unexpected port write")
    }
    fn use_cycles(&self, _: i32) {}
}
