//! What a challenge reads in the memory of a game.

use crate::json_view::View;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Format {
    /// Two decimal digits in each byte
    Bcd,
    /// One decimal digit in each byte
    Digits,
    Integer,
    /// Minutes, seconds and hundredths of a second, with two decimal digits in each byte. Read as hundredths.
    Time,
}

/// How `RetroArch` finds an address
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Space {
    /// The map that the core describes, with the addresses of the console
    Map,
    /// The main memory, from 0: all that the arcade cores as `FBNeo` give
    Ram,
}

impl Space {
    pub fn command(self) -> &'static str {
        match self {
            Space::Map => "READ_CORE_MEMORY",
            Space::Ram => "READ_CORE_RAM",
        }
    }
}

/// A number in the memory
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Cell {
    pub space: Space,
    /// As the core names it, which is the address on the console most of the time
    pub address: u32,
    pub length: usize,
    pub format: Format,
    /// The first byte is the smallest part of the number
    pub little: bool,
    /// The two bytes of each word are exchanged, as the 68000 cores give them
    pub swapped: bool,
    /// For the games that do not store the zeros at the end of the score
    pub multiplier: i64,
}

/// True when the number is one of these values
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Condition {
    pub cell: Cell,
    pub values: Vec<i64>,
    /// True for all the other values instead
    pub except: bool,
}

impl Cell {
    pub fn read(cell: View) -> Result<Self, &'static str> {
        let address = std::str::from_utf8(cell.field("address")).unwrap_or_default();
        let hexadecimal = address.bytes().all(|byte| byte.is_ascii_hexdigit());
        let address = u32::from_str_radix(address, 16)
            .ok()
            .filter(|_| hexadecimal);
        let length = cell.get("length");
        let length = if length.exists() {
            length.integer()
        } else {
            Some(1)
        };
        let multiplier = cell.get("multiplier");
        let multiplier = if multiplier.exists() {
            multiplier.integer()
        } else {
            Some(1)
        };
        let format = match cell.field("format") {
            b"bcd" => Format::Bcd,
            b"digits" => Format::Digits,
            b"time" => Format::Time,
            b"integer" | b"" => Format::Integer,
            _ => return Err("the format is not bcd, digits, time or integer"),
        };
        if format == Format::Time && length != Some(3) {
            return Err("the length of a time is not 3");
        }
        let cell = Cell {
            space: match cell.field("space") {
                b"map" | b"" => Space::Map,
                b"ram" => Space::Ram,
                _ => return Err("the space is not map or ram"),
            },
            address: address.ok_or("the address is not hexadecimal")?,
            length: length
                .filter(|length| (1..=8).contains(length))
                .ok_or("the length is not between 1 and 8")?,
            format,
            little: match cell.field("endian") {
                b"little" => true,
                b"big" | b"" => false,
                _ => return Err("the endian is not little or big"),
            },
            swapped: cell.get("swapped").is_true(),
            multiplier: multiplier
                .filter(|by| *by > 0)
                .ok_or("the multiplier is not positive")?,
        };
        Ok(cell)
    }

    /// The first byte to ask for, and how many: whole words when their bytes are exchanged
    pub fn span(&self) -> (u32, usize) {
        if !self.swapped {
            return (self.address, self.length);
        }
        let before = usize::from(self.address % 2 != 0);
        (
            self.address & !1,
            (before + self.length).next_multiple_of(2),
        )
    }

    /// The number that the bytes of the span make. Bytes that are not digits give nothing: the game is changing them.
    pub fn decode(&self, bytes: &[u8]) -> Option<i64> {
        let (first, length) = self.span();
        let mut bytes = bytes.get(..length)?.to_vec();
        if self.swapped {
            bytes.chunks_exact_mut(2).for_each(<[u8]>::reverse);
        }
        bytes.drain(..usize::from(self.address != first));
        bytes.truncate(self.length);
        if self.little {
            bytes.reverse();
        }
        let add =
            |number: i64, base: i64, digit: u8| number.checked_mul(base)?.checked_add(digit.into());
        let digit = |number, digit| {
            if digit < 10 {
                add(number, 10, digit)
            } else {
                None
            }
        };
        let pair = |number, byte: u8| digit(digit(number, byte >> 4)?, byte & 15);
        let number = if self.format == Format::Time {
            let [minutes, seconds, hundredths] = bytes[..] else {
                return None;
            };
            let seconds = pair(0, minutes)? * 60 + pair(0, seconds)?;
            seconds * 100 + pair(0, hundredths)?
        } else {
            bytes
                .iter()
                .try_fold(0, |number, &byte| match self.format {
                    Format::Digits => digit(number, byte),
                    Format::Integer => add(number, 256, byte),
                    Format::Bcd | Format::Time => pair(number, byte),
                })?
        };
        number.checked_mul(self.multiplier)
    }
}

impl Condition {
    pub fn read(condition: View) -> Result<Self, &'static str> {
        let mut values: Vec<i64> = condition
            .get("values")
            .items()
            .filter_map(View::integer)
            .collect();
        values.extend(condition.get("value").integer::<i64>());
        let except: Option<i64> = condition.get("not").integer();
        if except.is_some() && !values.is_empty() {
            return Err("there is a value and a \"not\"");
        }
        values.extend(except);
        if values.is_empty() {
            return Err("there is no value");
        }
        let cell = Cell::read(condition)?;
        Ok(Condition {
            cell,
            values,
            except: except.is_some(),
        })
    }

    pub fn holds(&self, number: i64) -> bool {
        self.values.contains(&number) != self.except
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::json::Json;

    fn cell(definition: &str) -> Result<Cell, &'static str> {
        Cell::read(View::root(&Json::parse(definition.as_bytes()).unwrap()))
    }

    #[test]
    fn numbers() {
        for (definition, bytes, number) in [
            (r#"{"address":"0"}"#, &[200][..], Some(200)),
            (
                r#"{"address":"0","length":3,"format":"time"}"#,
                &[0x02, 0x58, 0x34],
                Some(17_834),
            ),
            (
                r#"{"address":"0","length":3,"format":"time"}"#,
                &[0x02, 0x5a, 0x34],
                None,
            ),
            (r#"{"address":"0","length":2}"#, &[1, 2], Some(258)),
            (
                r#"{"address":"0","length":2,"endian":"little"}"#,
                &[1, 2],
                Some(513),
            ),
            (
                r#"{"address":"0","length":3,"format":"bcd"}"#,
                &[0x01, 0x23, 0x45],
                Some(12_345),
            ),
            (
                r#"{"address":"0","length":3,"format":"bcd"}"#,
                &[0x01, 0x2A, 0x45],
                None,
            ),
            (
                r#"{"address":"0","length":3,"format":"digits","multiplier":10}"#,
                &[1, 0, 7],
                Some(1070),
            ),
            (
                r#"{"address":"0","length":1,"format":"digits"}"#,
                &[10],
                None,
            ),
            (
                r#"{"address":"0","length":4,"format":"bcd","swapped":true}"#,
                &[0x34, 0x12, 0x78, 0x56],
                Some(12_345_678),
            ),
            (r#"{"address":"0","length":8}"#, &[255; 8], None),
            (r#"{"address":"0","length":2}"#, &[1], None),
        ] {
            assert_eq!(
                cell(definition).unwrap().decode(bytes),
                number,
                "{definition}"
            );
        }
    }

    #[test]
    fn wrong_cells() {
        for definition in [
            "{}",
            r#"{"address":"+1"}"#,
            r#"{"address":"123456789"}"#,
            r#"{"address":"0","length":0}"#,
            r#"{"address":"0","length":9}"#,
            r#"{"address":"0","format":"float"}"#,
            r#"{"address":"0","endian":"middle"}"#,
            r#"{"address":"0","multiplier":0}"#,
            r#"{"address":"0","space":"rom"}"#,
        ] {
            assert!(cell(definition).is_err(), "{definition}");
        }
    }

    #[test]
    fn conditions() {
        let read = |definition: &str| {
            Condition::read(View::root(&Json::parse(definition.as_bytes()).unwrap()))
        };
        let condition = read(r#"{"address":"1","values":[2,4]}"#).unwrap();
        assert!(condition.holds(4) && !condition.holds(3));
        assert!(read(r#"{"address":"1"}"#).is_err());
        let other = read(r#"{"address":"1","not":0}"#).unwrap();
        assert!(other.holds(4) && !other.holds(0));
        assert!(read(r#"{"address":"1","not":0,"value":1}"#).is_err());
    }

    #[test]
    fn bytes_of_exchanged_words() {
        for (definition, span, bytes, number) in [
            // Streets of Rage 2: three bytes from an even address
            (
                r#"{"address":"ef96","length":3,"format":"bcd","swapped":true}"#,
                (0xef96, 4),
                &[0x30, 0x02, 0xFF, 0x90][..],
                23_090,
            ),
            // one byte, on each side of its word
            (
                r#"{"address":"fdb6","swapped":true}"#,
                (0xfdb6, 2),
                &[7, 1],
                1,
            ),
            (
                r#"{"address":"fdb7","swapped":true}"#,
                (0xfdb6, 2),
                &[7, 1],
                7,
            ),
        ] {
            let cell = cell(definition).unwrap();
            assert_eq!(cell.span(), span);
            assert_eq!(cell.decode(bytes), Some(number), "{definition}");
        }
    }
}
