match e.factory_mailbox {
    Some((110948, 329)) if slot<329 => { if ram.read32(110956)==0 {3} else {0} },
    Some((86696, 16)) if slot<16 => { if ram.read32(86700) & (1<<slot) !=0 {1} else {2} },
    Some((75116, 16)) if slot<16 => { if ram.read32(75120) & (1<<slot) !=0 {1} else {2} },
    Some((61552, 128)) if slot<128 => { if ram.read32(61556)==0 { return 3; } let index=51676+slot*65; if ram.read8(index)==0 {return 2;} for (i,x) in out.iter_mut().take(11).enumerate() {*x=ram.read8(index+i as u32);} 1 },
    Some((0x11140, 32)) if slot < 32 => {
        // ATEK303's native list starts at 01. Rack's stable recall ID 0 is
        // native slot 32. Each native preset has a 15-byte name and used flag.
        if ram.read32(0x11140) == 0 { return 0; }
        let address = 0xb950 + ((slot + 31) % 32) * 472;
        if ram.read8(address + 15) != 1 { return 2; }
        for (i, byte) in out.iter_mut().take(15).enumerate() {
            let value = ram.read8(address + i as u32);
            if !(b' '..=b'~').contains(&value) { break; }
            *byte = value;
        }
        1
    },
    Some((0x15250, 62)) if (51..=54).contains(&slot) => {
        // Baile's native firmware publishes these pointers after validating
        // the imported samples. An erased slot can retain an old RAM header.
        if ram.read32(0x15250) == 0 { return 0; }
        let index = slot - 51;
        let header = 0x15b40 + index * 36;
        if ram.read32(0x1538c + index * 4) == 0 || ram.read32(header + 4) <= 64 { return 2; }
        for (i, byte) in out.iter_mut().take(11).enumerate() {
            let value = ram.read8(header + 12 + i as u32);
            if !(b' '..=b'~').contains(&value) { break; }
            *byte = value;
        }
        1
    },
    _ => 0,
}
