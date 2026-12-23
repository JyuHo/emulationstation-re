//! Computes an expression without calls or conditions: Dijkstra's shunting yard algorithm puts the
//! operators after their operands, then a stack does the rest.

use super::{is_name, is_space, Error, Host, Value};
use crate::{color, numbers};

enum Token<'a> {
    Operand(Value),
    Operator(&'a [u8]),
}

pub fn compute(text: &[u8], as_color: bool, host: &dyn Host) -> Result<Value, Error> {
    let mut stack: Vec<Value> = Vec::new();
    for token in Reader::read(text, as_color, host)? {
        match token {
            Token::Operator(operator) => {
                let (Some(right), Some(left)) = (stack.pop(), stack.pop()) else {
                    return Err(b"Invalid equation.".to_vec());
                };
                stack.push(apply(operator, &left, &right)?);
            }
            Token::Operand(value) if value == Value::default() => {
                return Err(b"Invalid token '0'.".to_vec());
            }
            Token::Operand(value) => stack.push(value),
        }
    }
    match stack.pop() {
        Some(value) if stack.is_empty() => Ok(value),
        _ => Err(b"Invalid evaluation.".to_vec()),
    }
}

fn is_equal(left: &Value, right: &Value) -> bool {
    match (left, right) {
        (
            Value {
                number: Some(left), ..
            },
            Value {
                number: Some(right),
                ..
            },
        ) => left == right,
        (
            Value {
                text: Some(text), ..
            },
            _,
        ) => *text == right.to_text(),
        _ => left.to_number() == right.to_number(),
    }
}

fn apply(operator: &[u8], left: &Value, right: &Value) -> Result<Value, Error> {
    if let (b"+", None, Some(text)) = (operator, left.number, &left.text) {
        return Ok([&text[..], &right.to_text()].concat()[..].into());
    }

    let numbers = || (left.to_number(), right.to_number());
    let compare =
        |test: fn(&f64, &f64) -> bool| f64::from(test(&left.to_number(), &right.to_number()));
    let integers = |operation: fn(i32, i32) -> i32| {
        f64::from(operation(left.to_number() as i32, right.to_number() as i32))
    };
    let (a, b) = numbers();
    Ok(Value::from(match operator {
        b"+" => a + b,
        b"-" => a - b,
        b"*" => a * b,
        b"/" if b == 0.0 => 0.0,
        b"/" => a / b,
        b"^" => a.powf(b),
        b"<<" => integers(|a, b| a.wrapping_shl(b as u32)),
        b">>" => integers(|a, b| a.wrapping_shr(b as u32)),
        b"&" => integers(|a, b| a & b),
        b"|" => integers(|a, b| a | b),
        b">" => compare(f64::gt),
        b">=" => compare(f64::ge),
        b"<" => compare(f64::lt),
        b"<=" => compare(f64::le),
        b"&&" => f64::from(a != 0.0 && b != 0.0),
        b"||" => f64::from(a != 0.0 || b != 0.0),
        b"==" => f64::from(is_equal(left, right)),
        b"!=" => f64::from(!is_equal(left, right)),
        b"!" => f64::from(b == 0.0),
        _ => {
            return Err([
                b"Unknown operator: ",
                &left.to_text()[..],
                b" ",
                operator,
                b" ",
                &right.to_text(),
                b".",
            ]
            .concat())
        }
    }))
}

fn precedence(operator: &[u8]) -> i32 {
    match operator {
        b"(" => -10,
        b"||" | b"|" => -3,
        b"&&" | b"&" => -2,
        b">" | b">=" | b"<" | b"<=" | b"==" | b"!=" => -1,
        b"<<" | b">>" => 1,
        b"+" | b"-" => 2,
        b"*" | b"/" => 3,
        b"^" => 4,
        b"!" => 5,
        _ => 0,
    }
}

struct Reader<'a> {
    rest: &'a [u8],
    output: Vec<Token<'a>>,
    operators: Vec<&'a [u8]>,
    /// An operator without anything before it has only one operand
    after_operator: bool,
}

impl<'a> Reader<'a> {
    fn read(text: &'a [u8], as_color: bool, host: &dyn Host) -> Result<Vec<Token<'a>>, Error> {
        let mut reader = Reader {
            rest: text,
            output: Vec::new(),
            operators: Vec::new(),
            after_operator: true,
        };
        reader.take_while(is_space);
        while let Some(first) = reader.rest.first() {
            if as_color && reader.is_color() {
                let color = color::parse(reader.rest).unwrap_or_default();
                reader.rest = &[];
                reader.operand(f64::from(color as i32));
            } else {
                match first {
                    b'0'..=b'9' => {
                        let (number, length) = numbers::leading_double(reader.rest);
                        reader.rest = &reader.rest[length..];
                        reader.operand(number);
                    }
                    b'"' | b'\'' => {
                        reader.rest = &reader.rest[1..];
                        let text = reader.take_while(|byte| byte != *first);
                        reader.skip_byte();
                        reader.operand(text);
                    }
                    b'(' => {
                        reader.operators.push(b"(");
                        reader.skip_byte();
                    }
                    b')' => {
                        reader.close();
                        reader.skip_byte();
                    }
                    b'{' | b'$' => reader.variable(host)?,
                    byte if is_name(*byte) => reader.variable(host)?,
                    _ => reader.operator()?,
                }
            }
            reader.take_while(is_space);
        }
        while let Some(operator) = reader.operators.pop() {
            reader.output.push(Token::Operator(operator));
        }
        Ok(reader.output)
    }

    fn take_while(&mut self, accept: impl Fn(u8) -> bool) -> &'a [u8] {
        let end = self.rest.iter().position(|byte| !accept(*byte));
        let (taken, rest) = self.rest.split_at(end.unwrap_or(self.rest.len()));
        self.rest = rest;
        taken
    }

    fn skip_byte(&mut self) {
        self.rest = self.rest.get(1..).unwrap_or_default();
    }

    fn operand(&mut self, value: impl Into<Value>) {
        self.output.push(Token::Operand(value.into()));
        self.after_operator = false;
    }

    /// A color can only be the end of the expression.
    fn is_color(&self) -> bool {
        const ENDS: &[u8] = b" \xA0&|><=!+-*^/?:{}()$.'\"";
        !self.rest.iter().any(|byte| ENDS.contains(byte)) && color::is_color(self.rest)
    }

    fn close(&mut self) {
        while let Some(operator) = self.operators.pop() {
            if operator == b"(" {
                break;
            }
            self.output.push(Token::Operator(operator));
        }
    }

    fn push_operator(&mut self, operator: &'a [u8]) {
        while let Some(top) = self.operators.last() {
            if precedence(operator) > precedence(top) {
                break;
            }
            self.output.push(Token::Operator(top));
            self.operators.pop();
        }
        self.operators.push(operator);
        self.after_operator = true;
    }

    fn operator(&mut self) -> Result<(), Error> {
        let start = self.rest;
        self.skip_byte();
        let more = self.take_while(|byte| {
            !(is_space(byte)
                || is_name(byte)
                || byte.is_ascii_digit()
                || b"()\"'${}".contains(&byte))
        });
        let operator = &start[..1 + more.len()];
        if self.after_operator {
            if !matches!(operator, b"-" | b"+" | b"!") {
                return Err([b"Unrecognized unary operator: '", operator, b"'"].concat());
            }
            self.output.push(Token::Operand(0.0.into()));
        }
        self.push_operator(operator);
        Ok(())
    }

    /// `name`, `{name}` or `${name}`: in braces, a name can have any character.
    fn variable(&mut self, host: &dyn Host) -> Result<(), Error> {
        if !host.has_variables() {
            return Err(b"Detected variable, but the variable map is null.".to_vec());
        }

        if self.rest.starts_with(b"${") {
            self.skip_byte();
        }
        let name = if self.rest.starts_with(b"{") {
            self.skip_byte();
            let name = self.take_while(|byte| byte != b'}');
            self.skip_byte();
            name
        } else {
            let start = self.rest;
            self.skip_byte();
            let more = self.take_while(|byte| is_name(byte) || byte == b'.');
            &start[..1 + more.len()]
        };

        match name {
            b"true" => self.operand(1.0),
            b"false" => self.operand(0.0),
            _ => match (host.variable(name), name) {
                (Some(value), _) => self.operand(value),
                (None, b"and") => self.word(b"&&"),
                (None, b"or") => self.word(b"||"),
                _ => return Err([b"Unable to find the variable '", name, b"'."].concat()),
            },
        }
        Ok(())
    }

    fn word(&mut self, operator: &'static [u8]) {
        if self.after_operator {
            self.output.push(Token::Operand(0.0.into()));
        }
        self.push_operator(operator);
    }
}
