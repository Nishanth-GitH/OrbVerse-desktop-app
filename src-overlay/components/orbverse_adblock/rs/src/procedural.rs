// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Procedural cosmetic filters without adblock-rust's `css-validation`
//! feature (docs/ADBLOCK-PLAN.md 2.6, A5).
//!
//! `css-validation` would pull `cssparser`, `selectors` and about a dozen
//! more crates (with build scripts) into the Chromium build; none of them is
//! vendored in Chromium 159. Without it, adblock-rust hands procedural rules
//! such as `example.com##.post:has-text(Sponsored):upward(2)` through as one
//! "CSS selector" string. This module splits such strings into the same
//! operator list adblock-rust produces with the feature on
//! (`{"selector":[{"type":"css-selector","arg":".post"},
//! {"type":"has-text","arg":"Sponsored"},{"type":"upward","arg":"2"}]}`),
//! which the renderer's procedural content script applies.
//!
//! Operators: `has-text` (also `:-abp-contains`, `:contains`),
//! `matches-attr`, `matches-css`, `matches-css-before`, `matches-css-after`,
//! `matches-path`, `min-text-length`, `upward` (also `:nth-ancestor`),
//! `xpath`. `:-abp-has(...)` and `:if(...)` become native CSS `:has(...)`,
//! `:if-not(...)` becomes `:not(:has(...))`, when their argument is plain
//! CSS. Anything else (`:others`, `:shadow`, `:watch-attr`, operators nested
//! inside `:not()` / `:has()`, ...) makes the rule invalid and it is dropped,
//! as uBlock Origin drops rules it cannot parse.

use serde_json::{json, Value};

/// Operators kept as procedural steps: (spelling in rules, adblock-rust
/// operator type).
const STEP_OPERATORS: &[(&str, &str)] = &[
    ("has-text", "has-text"),
    ("-abp-contains", "has-text"),
    ("contains", "has-text"),
    ("matches-attr", "matches-attr"),
    ("matches-css-before", "matches-css-before"),
    ("matches-css-after", "matches-css-after"),
    ("matches-css", "matches-css"),
    ("matches-path", "matches-path"),
    ("min-text-length", "min-text-length"),
    ("nth-ancestor", "upward"),
    ("upward", "upward"),
    ("xpath", "xpath"),
];

/// Operators rewritten to native CSS when their argument is plain CSS.
const CSS_REWRITES: &[(&str, &str, &str)] = &[
    ("-abp-has", ":has(", ")"),
    ("if-not", ":not(:has(", "))"),
    ("if", ":has(", ")"),
];

/// Known procedural or action operators this module does not implement;
/// their presence invalidates the rule.
const UNSUPPORTED_OPERATORS: &[&str] = &[
    "-abp-properties",
    "matches-media",
    "matches-prop",
    "others",
    "remove",
    "remove-attr",
    "remove-class",
    "shadow",
    "style",
    "watch-attr",
    "watch-attrs",
];

/// Longest argument accepted for one operator (regular expressions in
/// uBlock Origin's lists stay well below this).
const MAX_ARG_LEN: usize = 2048;

/// One step of a procedural selector.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Step {
    /// adblock-rust operator type ("css-selector", "has-text", ...).
    pub kind: &'static str,
    pub arg: String,
}

/// Returns the byte index just past the `)` that closes the `(` before
/// `start`, honouring quotes, backslash escapes and nested parentheses, or
/// None if the parentheses are unbalanced.
fn find_closing_paren(s: &str, start: usize) -> Option<usize> {
    let bytes = s.as_bytes();
    let mut depth = 1usize;
    let mut quote: Option<u8> = None;
    let mut i = start;
    while i < bytes.len() {
        let c = bytes[i];
        if c == b'\\' {
            i += 2;
            continue;
        }
        match quote {
            Some(q) => {
                if c == q {
                    quote = None;
                }
            }
            None => match c {
                b'"' | b'\'' => quote = Some(c),
                b'(' => depth += 1,
                b')' => {
                    depth -= 1;
                    if depth == 0 {
                        return Some(i + 1);
                    }
                }
                _ => {}
            },
        }
        i += 1;
    }
    None
}

/// Name of the pseudo-class starting at `s[at]` (just after its `:`), if it
/// is followed by `(`.
fn pseudo_name(s: &str, at: usize) -> Option<&str> {
    let rest = &s[at..];
    let len = rest
        .bytes()
        .take_while(|b| b.is_ascii_alphanumeric() || *b == b'-')
        .count();
    if len == 0 || rest.as_bytes().get(len) != Some(&b'(') {
        return None;
    }
    Some(&rest[..len])
}

/// True if a plain CSS part still contains something that is not CSS.
fn contains_procedural(css: &str) -> bool {
    let bytes = css.as_bytes();
    let mut i = 0;
    while i < bytes.len() {
        if bytes[i] == b':' {
            if let Some(name) = pseudo_name(css, i + 1) {
                if STEP_OPERATORS.iter().any(|(n, _)| *n == name)
                    || CSS_REWRITES.iter().any(|(n, _, _)| *n == name)
                    || UNSUPPORTED_OPERATORS.contains(&name)
                {
                    return true;
                }
            }
        }
        i += 1;
    }
    false
}

/// True if `selector` contains a procedural or action operator, i.e. it is
/// not plain CSS.
pub fn has_procedural_operator(selector: &str) -> bool {
    contains_procedural(selector)
}

/// Normalises a CSS part between procedural steps. A part that follows a
/// step keeps one leading space when it started with white space (a
/// descendant combinator), so the content script can tell `:upward(1) .x`
/// (descendants) from `:upward(1).x` (filter).
fn push_css(steps: &mut Vec<Step>, css: &str) {
    let trimmed_end = css.trim_end();
    if trimmed_end.trim_start().is_empty() {
        return;
    }
    let arg = if steps.is_empty() {
        trimmed_end.trim_start().to_string()
    } else if trimmed_end.starts_with(char::is_whitespace) {
        format!(" {}", trimmed_end.trim_start())
    } else {
        trimmed_end.to_string()
    };
    // Two CSS parts in a row cannot happen: steps alternate.
    steps.push(Step { kind: "css-selector", arg });
}

/// Splits a selector into procedural steps. Returns None when the selector
/// cannot be applied (unsupported or malformed operator, procedural operator
/// inside a CSS function, no leading CSS selector, or no procedural step at
/// all).
pub fn parse_procedural(selector: &str) -> Option<Vec<Step>> {
    let s = selector.trim();
    let bytes = s.as_bytes();
    let mut steps: Vec<Step> = Vec::new();
    let mut css = String::new();
    let mut has_step = false;
    let mut i = 0;
    let mut bracket_depth = 0usize;
    let mut paren_depth = 0usize;
    let mut quote: Option<u8> = None;
    while i < bytes.len() {
        let c = bytes[i];
        if c == b'\\' {
            let end = (i + 2).min(bytes.len());
            css.push_str(&s[i..end]);
            i = end;
            continue;
        }
        if let Some(q) = quote {
            if c == q {
                quote = None;
            }
            css.push(c as char);
            i += 1;
            continue;
        }
        match c {
            b'"' | b'\'' => quote = Some(c),
            b'[' => bracket_depth += 1,
            b']' => bracket_depth = bracket_depth.saturating_sub(1),
            b'(' => paren_depth += 1,
            b')' => paren_depth = paren_depth.saturating_sub(1),
            b':' if bracket_depth == 0 => {
                if let Some(name) = pseudo_name(s, i + 1) {
                    let open = i + 1 + name.len() + 1;
                    let step = STEP_OPERATORS.iter().find(|(n, _)| *n == name);
                    let rewrite = CSS_REWRITES.iter().find(|(n, _, _)| *n == name);
                    if step.is_some() || rewrite.is_some() || UNSUPPORTED_OPERATORS.contains(&name)
                    {
                        // Operators are not allowed inside :not() / :has().
                        if paren_depth > 0 {
                            return None;
                        }
                        let close = find_closing_paren(s, open)?;
                        let arg = s[open..close - 1].trim();
                        if arg.len() > MAX_ARG_LEN {
                            return None;
                        }
                        if let Some((_, kind)) = step {
                            if arg.is_empty() {
                                return None;
                            }
                            push_css(&mut steps, &css);
                            css.clear();
                            if steps.is_empty() {
                                // A rule must start with a CSS selector.
                                return None;
                            }
                            steps.push(Step { kind, arg: arg.to_string() });
                            has_step = true;
                        } else if let Some((_, prefix, suffix)) = rewrite {
                            if arg.is_empty() || contains_procedural(arg) {
                                return None;
                            }
                            css.push_str(prefix);
                            css.push_str(arg);
                            css.push_str(suffix);
                        } else {
                            return None;
                        }
                        i = close;
                        continue;
                    }
                }
            }
            _ => {}
        }
        css.push(c as char);
        i += 1;
    }
    if quote.is_some() || bracket_depth != 0 || paren_depth != 0 {
        return None;
    }
    push_css(&mut steps, &css);
    if !has_step {
        return None;
    }
    // Validate step arguments the content script relies on.
    for step in &steps {
        match step.kind {
            "upward" => {
                if let Ok(n) = step.arg.parse::<u32>() {
                    if !(1..=256).contains(&n) {
                        return None;
                    }
                } else if contains_procedural(&step.arg) {
                    return None;
                }
            }
            "min-text-length" => {
                step.arg.parse::<u32>().ok()?;
            }
            _ => {}
        }
    }
    Some(steps)
}

/// Rewrites a selector that only needs CSS rewrites (`:-abp-has` -> `:has`)
/// into plain CSS. Returns None if it has procedural steps or is invalid.
pub fn rewrite_to_css(selector: &str) -> Option<String> {
    if !contains_procedural(selector) {
        return Some(selector.to_string());
    }
    // Parse with a dummy step check: no steps allowed.
    let s = selector.trim();
    let mut out = String::new();
    let mut i = 0;
    let bytes = s.as_bytes();
    let mut bracket_depth = 0usize;
    let mut quote: Option<u8> = None;
    while i < bytes.len() {
        let c = bytes[i];
        if c == b'\\' {
            let end = (i + 2).min(bytes.len());
            out.push_str(&s[i..end]);
            i = end;
            continue;
        }
        if let Some(q) = quote {
            if c == q {
                quote = None;
            }
            out.push(c as char);
            i += 1;
            continue;
        }
        match c {
            b'"' | b'\'' => quote = Some(c),
            b'[' => bracket_depth += 1,
            b']' => bracket_depth = bracket_depth.saturating_sub(1),
            b':' if bracket_depth == 0 => {
                if let Some(name) = pseudo_name(s, i + 1) {
                    if let Some((_, prefix, suffix)) =
                        CSS_REWRITES.iter().find(|(n, _, _)| *n == name)
                    {
                        let open = i + 1 + name.len() + 1;
                        let close = find_closing_paren(s, open)?;
                        let arg = s[open..close - 1].trim();
                        if arg.is_empty() || contains_procedural(arg) {
                            return None;
                        }
                        out.push_str(prefix);
                        out.push_str(arg);
                        out.push_str(suffix);
                        i = close;
                        continue;
                    }
                    if STEP_OPERATORS.iter().any(|(n, _)| *n == name)
                        || UNSUPPORTED_OPERATORS.contains(&name)
                    {
                        return None;
                    }
                }
            }
            _ => {}
        }
        out.push(c as char);
        i += 1;
    }
    Some(out)
}

fn steps_to_json(steps: &[Step]) -> Value {
    Value::Array(
        steps
            .iter()
            .map(|s| json!({"type": s.kind, "arg": s.arg}))
            .collect(),
    )
}

/// JSON of a hide rule with procedural steps (no action: hide), in
/// adblock-rust's `ProceduralOrActionFilter` format.
pub fn procedural_hide_json(selector: &str) -> Option<String> {
    let steps = parse_procedural(selector)?;
    Some(json!({ "selector": steps_to_json(&steps) }).to_string())
}

/// Normalises one adblock-rust procedural/action filter (JSON). Without
/// `css-validation` its `css-selector` parts may still hold procedural
/// operators: they are split into steps here. Returns None if the filter
/// cannot be applied.
pub fn normalize_action_json(json_text: &str) -> Option<String> {
    let mut value: Value = serde_json::from_str(json_text).ok()?;
    let parts = value.get("selector")?.as_array()?.clone();
    let mut steps: Vec<Value> = Vec::new();
    for part in parts {
        let kind = part.get("type")?.as_str()?;
        let arg = part.get("arg").and_then(Value::as_str).unwrap_or_default();
        if kind == "css-selector" && contains_procedural(arg) {
            if let Some(css) = rewrite_to_css(arg) {
                steps.push(json!({"type": "css-selector", "arg": css}));
            } else {
                let parsed = parse_procedural(arg)?;
                let mut parsed = steps_to_json(&parsed).as_array()?.clone();
                // A css part after a step keeps its leading space marker.
                if !steps.is_empty() {
                    if let Some(first) = parsed.first_mut() {
                        if first.get("type").and_then(Value::as_str) == Some("css-selector") {
                            let a = first["arg"].as_str().unwrap_or_default().to_string();
                            if arg.starts_with(char::is_whitespace) && !a.starts_with(' ') {
                                first["arg"] = Value::String(format!(" {a}"));
                            }
                        }
                    }
                }
                steps.extend(parsed);
            }
        } else {
            steps.push(part);
        }
    }
    if steps.is_empty()
        || steps[0].get("type").and_then(Value::as_str) != Some("css-selector")
    {
        return None;
    }
    value["selector"] = Value::Array(steps);
    Some(value.to_string())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn kinds(steps: &[Step]) -> Vec<(&str, &str)> {
        steps.iter().map(|s| (s.kind, s.arg.as_str())).collect()
    }

    #[test]
    fn splits_steps() {
        let s = parse_procedural(".post:has-text(Sponsored):upward(2)").unwrap();
        assert_eq!(
            kinds(&s),
            vec![("css-selector", ".post"), ("has-text", "Sponsored"), ("upward", "2")]
        );
    }

    #[test]
    fn regex_and_parens_in_args() {
        let s = parse_procedural(r"div:has-text(/^Ad(vert)?\)$/i) > span").unwrap();
        assert_eq!(
            kinds(&s),
            vec![
                ("css-selector", "div"),
                ("has-text", r"/^Ad(vert)?\)$/i"),
                ("css-selector", " > span"),
            ]
        );
    }

    #[test]
    fn aliases() {
        let s = parse_procedural("div:-abp-contains(Ad):nth-ancestor(1)").unwrap();
        assert_eq!(kinds(&s), vec![("css-selector", "div"), ("has-text", "Ad"), ("upward", "1")]);
        let s = parse_procedural("div:-abp-has(.ad):has-text(x)").unwrap();
        assert_eq!(kinds(&s), vec![("css-selector", "div:has(.ad)"), ("has-text", "x")]);
    }

    #[test]
    fn rejects_bad_rules() {
        assert!(parse_procedural(":has-text(x)").is_none(), "no leading selector");
        assert!(parse_procedural("div:has-text(x").is_none(), "unbalanced");
        assert!(parse_procedural("div:not(:has-text(x))").is_none(), "nested");
        assert!(parse_procedural("div:others()").is_none(), "unsupported");
        assert!(parse_procedural("div:upward(0)").is_none(), "upward range");
        assert!(parse_procedural("div:min-text-length(abc)").is_none());
        assert!(parse_procedural("div.plain").is_none(), "no step");
        assert!(parse_procedural("div[title=\":has-text(x)\"]").is_none(), "inside quotes");
    }

    #[test]
    fn attribute_values_are_not_operators() {
        let s = parse_procedural("a[data-x=\"a:b\"]:has-text(y)").unwrap();
        assert_eq!(kinds(&s)[0], ("css-selector", "a[data-x=\"a:b\"]"));
    }

    #[test]
    fn css_rewrites() {
        assert_eq!(rewrite_to_css("div:-abp-has(> .ad)").as_deref(), Some("div:has(> .ad)"));
        assert_eq!(rewrite_to_css("div:if-not(.x)").as_deref(), Some("div:not(:has(.x))"));
        assert_eq!(rewrite_to_css("div:has-text(x)"), None);
        assert_eq!(rewrite_to_css(".plain").as_deref(), Some(".plain"));
    }

    #[test]
    fn hide_json_format() {
        let j = procedural_hide_json("div:has-text(Ad)").unwrap();
        let v: Value = serde_json::from_str(&j).unwrap();
        assert_eq!(v["selector"][0]["type"], "css-selector");
        assert_eq!(v["selector"][1]["type"], "has-text");
        assert!(v.get("action").is_none());
    }

    #[test]
    fn action_json_is_split() {
        let input = r#"{"selector":[{"type":"css-selector","arg":".a:has-text(x)"}],"action":{"type":"remove"}}"#;
        let out: Value = serde_json::from_str(&normalize_action_json(input).unwrap()).unwrap();
        assert_eq!(out["selector"][1]["type"], "has-text");
        assert_eq!(out["action"]["type"], "remove");
        let plain = r#"{"selector":[{"type":"css-selector","arg":".a"}],"action":{"type":"style","arg":"color: red"}}"#;
        assert!(normalize_action_json(plain).is_some());
        assert!(normalize_action_json("not json").is_none());
        let bad = r#"{"selector":[{"type":"css-selector","arg":".a:others()"}],"action":{"type":"remove"}}"#;
        assert!(normalize_action_json(bad).is_none());
    }
}
