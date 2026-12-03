#[derive(Default)]
pub struct MidiInput {
    message: Vec<u8>,
    running_status: Option<u8>,
    discard_sysex: bool,
}

impl MidiInput {
    pub fn push(&mut self, byte: u8, mut send: impl FnMut(&[u8])) {
        if byte >= 0xf8 {
            send(&[byte]);
            return;
        }
        if byte == 0xf7 && self.message.first() == Some(&0xf0) {
            if !self.discard_sysex {
                self.message.push(byte);
                send(&self.message);
            }
            self.message.clear();
            self.discard_sysex = false;
            return;
        }
        if byte >= 0x80 {
            self.message.clear();
            self.discard_sysex = false;
            self.running_status = (byte < 0xf0).then_some(byte);
            self.message.push(byte);
        } else {
            if self.message.is_empty() {
                let Some(status) = self.running_status else { return };
                self.message.push(status);
            }
            if self.message.len() >= 65_535 {
                self.discard_sysex = true;
                return;
            }
            self.message.push(byte);
        }
        let length = match self.message[0] {
            0xc0..=0xdf | 0xf1 | 0xf3 => 2,
            0x80..=0xef | 0xf2 => 3,
            0xf0 => return,
            _ => 1,
        };
        if self.message.len() == length {
            send(&self.message);
            self.message.clear();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::MidiInput;

    #[test]
    fn reassembles_messages_without_reordering_realtime() {
        let mut input = MidiInput::default();
        let mut actual = Vec::new();
        for byte in [0x90, 60, 0xf8, 100, 61, 0, 0xc2, 3, 0xf0, 0x7d, 0xfa, 0xf7, 62, 1] {
            input.push(byte, |message| actual.push(message.to_vec()));
        }
        assert_eq!(actual, [
            vec![0xf8], vec![0x90, 60, 100], vec![0x90, 61, 0], vec![0xc2, 3],
            vec![0xfa], vec![0xf0, 0x7d, 0xf7],
        ]);
    }
}
