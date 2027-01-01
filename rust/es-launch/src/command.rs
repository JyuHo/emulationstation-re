// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The command of an emulator as one line for a POSIX shell.

use es_utils::text::shell_quote;
use std::collections::BTreeMap;

fn words(line: &mut Vec<u8>, environment: &BTreeMap<Vec<u8>, Vec<u8>>, arguments: &[Vec<u8>]) {
    for (name, value) in environment {
        line.extend_from_slice(name);
        line.push(b'=');
        shell_quote(value, |piece| line.extend_from_slice(piece));
        line.push(b' ');
    }
    for (index, argument) in arguments.iter().enumerate() {
        if index > 0 {
            line.push(b' ');
        }
        shell_quote(argument, |piece| line.extend_from_slice(piece));
    }
}

fn wrapped(line: Vec<u8>, prefix: &[u8], suffix: &[u8]) -> Vec<u8> {
    let mut full = Vec::with_capacity(prefix.len() + line.len() + suffix.len());
    full.extend_from_slice(prefix);
    full.extend_from_slice(&line);
    full.extend_from_slice(suffix);
    full
}

/// A command as one POSIX shell line: the variables, then the program and its arguments, each single-quoted.
/// The commands of `before` come first, separated by ` ; `, and all of them are in `{ ... ; }` when there are
/// any. A non-empty `working_directory` is entered first with `cd '...' &&`.
pub fn shell_line(
    environment: &BTreeMap<Vec<u8>, Vec<u8>>,
    arguments: &[Vec<u8>],
    before: &[Vec<Vec<u8>>],
    working_directory: &[u8],
) -> Vec<u8> {
    let mut line = Vec::new();
    for step in before {
        words(&mut line, environment, step);
        line.extend_from_slice(b" ; ");
    }
    words(&mut line, environment, arguments);

    if !before.is_empty() {
        // one command for the redirections ES adds after it
        line = wrapped(line, b"{ ", b" ; }");
    }

    if !working_directory.is_empty() {
        let mut command = b"cd ".to_vec();
        shell_quote(working_directory, |piece| command.extend_from_slice(piece));
        command.extend_from_slice(b" && ");
        command.extend_from_slice(&line);
        line = command;
    }

    line
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(value: Vec<u8>) -> String {
        String::from_utf8(value).unwrap()
    }

    #[test]
    fn commands_are_quoted_for_the_shell() {
        let environment = BTreeMap::from([
            (b"B".to_vec(), b"x y".to_vec()),
            (b"A".to_vec(), b"it's".to_vec()),
        ]);
        let arguments = vec![b"dolphin-emu".to_vec(), b"/roms/My Game's.iso".to_vec()];
        let before = vec![vec![b"rpcs3".to_vec(), b"--installfw".to_vec()]];
        assert_eq!(
            text(shell_line(&environment, &arguments, &before, b"/tmp/x y")),
            "cd '/tmp/x y' && { A='it'\\''s' B='x y' 'rpcs3' '--installfw' ; A='it'\\''s' B='x y' 'dolphin-emu' '/roms/My Game'\\''s.iso' ; }"
        );
        assert_eq!(
            text(shell_line(&BTreeMap::new(), &arguments, &[], b"")),
            "'dolphin-emu' '/roms/My Game'\\''s.iso'"
        );
    }
}
