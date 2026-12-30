// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! uBlock Origin list pre-parsing directives (`!#if`, `!#else`, `!#endif`).
//!
//! uBO's own lists (and some others) wrap rules in conditional blocks such
//! as `!#if cap_html_filtering ... !#else ... !#endif` or `!#if ext_ubol`.
//! adblock-rust 0.14 treats every `!` line as a comment, so without this
//! step it would load *both* branches: rules meant for uBO Lite, Safari,
//! Firefox or mobile, and the HTML-filtering variants next to their
//! scriptlet fallbacks (several of them on YouTube). Brave preprocesses the
//! lists before they reach adblock-rust; Orbverse does it here, written for
//! Orbverse from the directive syntax uBO documents
//! (github.com/gorhill/uBlock/wiki/Static-filter-syntax#if-condition).
//!
//! `!#include` lines are left as comments: the included uBO files are
//! separate catalog entries (see filter_list_catalog.cc).

/// The environment Orbverse matches: a Chromium browser running adblock-rust,
/// i.e. uBlock Origin (MV2-like capabilities) on desktop Chromium, without
/// HTML filtering (`##^`, `$replace`). Unknown tokens are false, as in uBO.
fn token_value(token: &str) -> bool {
    matches!(token, "env_chromium" | "cap_user_stylesheet" | "ext_ublock")
}

struct ExprParser<'a> {
    tokens: Vec<&'a str>,
    pos: usize,
}

impl<'a> ExprParser<'a> {
    fn new(expr: &'a str) -> Self {
        let mut tokens = Vec::new();
        let bytes = expr.as_bytes();
        let mut i = 0;
        while i < bytes.len() {
            let c = bytes[i];
            if c.is_ascii_whitespace() {
                i += 1;
            } else if expr[i..].starts_with("&&") || expr[i..].starts_with("||") {
                tokens.push(&expr[i..i + 2]);
                i += 2;
            } else if c == b'!' || c == b'(' || c == b')' {
                tokens.push(&expr[i..i + 1]);
                i += 1;
            } else {
                let start = i;
                while i < bytes.len()
                    && (bytes[i].is_ascii_alphanumeric() || bytes[i] == b'_')
                {
                    i += 1;
                }
                if i == start {
                    // Unknown character: make the expression invalid.
                    tokens.push("?");
                    i += 1;
                } else {
                    tokens.push(&expr[start..i]);
                }
            }
        }
        Self { tokens, pos: 0 }
    }

    fn peek(&self) -> Option<&'a str> {
        self.tokens.get(self.pos).copied()
    }

    fn or(&mut self) -> Option<bool> {
        let mut value = self.and()?;
        while self.peek() == Some("||") {
            self.pos += 1;
            let rhs = self.and()?;
            value = value || rhs;
        }
        Some(value)
    }

    fn and(&mut self) -> Option<bool> {
        let mut value = self.unary()?;
        while self.peek() == Some("&&") {
            self.pos += 1;
            let rhs = self.unary()?;
            value = value && rhs;
        }
        Some(value)
    }

    fn unary(&mut self) -> Option<bool> {
        let token = self.peek()?;
        self.pos += 1;
        match token {
            "!" => self.unary().map(|v| !v),
            "(" => {
                let v = self.or()?;
                if self.peek() != Some(")") {
                    return None;
                }
                self.pos += 1;
                Some(v)
            }
            "&&" | "||" | ")" | "?" => None,
            ident => Some(token_value(ident)),
        }
    }
}

/// Evaluates the condition of an `!#if` line. A malformed condition is
/// false (the block is skipped).
pub fn evaluate_condition(expr: &str) -> bool {
    let mut parser = ExprParser::new(expr);
    match parser.or() {
        Some(v) if parser.pos == parser.tokens.len() => v,
        _ => false,
    }
}

fn directive(line: &str) -> Option<(&str, &str)> {
    let rest = line.trim_start().strip_prefix("!#")?;
    let end = rest
        .find(|c: char| !c.is_ascii_alphabetic())
        .unwrap_or(rest.len());
    let (name, args) = rest.split_at(end);
    match name {
        "if" | "else" | "endif" => Some((name, args.trim())),
        _ => None,
    }
}

/// Removes the lines of conditional blocks whose condition is false for
/// Orbverse, and the directive lines themselves. Text without directives
/// is returned unchanged (borrowed copy avoided by the caller checking
/// [`has_directives`] first). An unmatched `!#else` / `!#endif` is ignored;
/// an unterminated `!#if` block runs to the end of the list, as in uBO.
pub fn preprocess(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    // One entry per open `!#if`: (this branch active, parent active).
    let mut stack: Vec<(bool, bool)> = Vec::new();
    let mut active = true;
    for line in text.split_inclusive('\n') {
        match directive(line.trim_end_matches(['\r', '\n'])) {
            Some(("if", expr)) => {
                let parent = active;
                let branch = evaluate_condition(expr);
                stack.push((branch, parent));
                active = parent && branch;
            }
            Some(("else", _)) => {
                if let Some(top) = stack.last_mut() {
                    top.0 = !top.0;
                    active = top.1 && top.0;
                }
            }
            Some(("endif", _)) => {
                if let Some((_, parent)) = stack.pop() {
                    active = parent;
                }
            }
            _ => {
                if active {
                    out.push_str(line);
                }
            }
        }
    }
    out
}

/// True if the list contains at least one `!#if` directive.
pub fn has_directives(text: &str) -> bool {
    text.contains("!#if")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn conditions() {
        assert!(evaluate_condition("env_chromium"));
        assert!(evaluate_condition("!cap_html_filtering"));
        assert!(!evaluate_condition("cap_html_filtering"));
        assert!(!evaluate_condition("ext_ubol"));
        assert!(evaluate_condition("!ext_ubol"));
        assert!(!evaluate_condition("env_mobile"));
        assert!(!evaluate_condition("env_firefox || env_safari"));
        assert!(evaluate_condition("env_chromium && !env_mv3"));
        assert!(evaluate_condition("(env_firefox || env_chromium) && !ext_ubol"));
        assert!(!evaluate_condition("adguard_ext_chromium"));
        assert!(!evaluate_condition(""));
        assert!(!evaluate_condition("env_chromium &&"));
        assert!(!evaluate_condition("(env_chromium"));
        assert!(!evaluate_condition("env-chromium"));
    }

    #[test]
    fn blocks() {
        let text = "a\n!#if cap_html_filtering\nhtml\n!#else\nscriptlet\n!#endif\nb\n\
                    !#if !env_mv3\n!#if env_firefox\nff\n!#endif\nmv2\n!#endif\n\
                    !#if ext_ubol\nubol\n!#if env_chromium\nnested\n!#endif\n!#else\nfull\n!#endif\n";
        assert_eq!(preprocess(text), "a\nscriptlet\nb\nmv2\nfull\n");
    }

    #[test]
    fn crlf_unterminated_and_stray() {
        assert_eq!(preprocess("a\r\n!#if env_safari\r\nx\r\n"), "a\r\n");
        assert_eq!(preprocess("!#endif\n!#else\na\n"), "a\n");
        assert_eq!(preprocess("!#include filters-2026.txt\nb"), "!#include filters-2026.txt\nb");
        assert!(!has_directives("a\n!#include x.txt\n"));
    }
}
