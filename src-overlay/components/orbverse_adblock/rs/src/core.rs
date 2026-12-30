// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Pure-Rust core of the Orbverse ad blocker bridge.
//!
//! Everything with logic lives here so it can be unit tested with plain
//! `cargo test` on Linux (docs/ADBLOCK-PLAN.md 2.4, 7.1). `ffi.rs` is only a
//! thin cxx wrapper over these types.

use std::collections::HashSet;

use adblock::blocker::BlockerResult;
use adblock::lists::{ExpiresInterval, FilterSet, ParseOptions};
use adblock::resources::{PermissionMask, Resource};
use adblock::Engine;

/// Permission bits for lists that may use `trusted-*` scriptlets
/// (uBlock Origin's own lists, the user's own rules, the signed Orbverse
/// unbreak list). Every other list gets 0.
pub const PERMISSION_TRUSTED: u8 = 0xff;

/// Information about a list that was added to a [`OrbFilterSet`].
#[derive(Debug, Default, Clone, PartialEq)]
pub struct ListInfo {
    /// Index the engine reports back in [`MatchOutcome::list_index`].
    pub source_index: i32,
    /// Non-empty, non-comment lines (an estimate of the rule count; cheap).
    pub rule_lines: u32,
    /// `! Title:` header, or empty.
    pub title: String,
    /// `! Homepage:` header, or empty.
    pub homepage: String,
    /// `! Expires:` header in hours, or 0 when missing.
    pub expires_hours: u16,
}

/// Reads the list header only (`! Title`, `! Expires`, ...).
pub fn read_list_info(text: &str) -> ListInfo {
    let metadata = adblock::lists::read_list_metadata(text);
    ListInfo {
        source_index: -1,
        rule_lines: count_rule_lines(text),
        title: metadata.title.unwrap_or_default(),
        homepage: metadata.homepage.unwrap_or_default(),
        expires_hours: expires_to_hours(metadata.expires.as_ref()),
    }
}

fn expires_to_hours(expires: Option<&ExpiresInterval>) -> u16 {
    match expires {
        Some(ExpiresInterval::Hours(h)) => *h,
        Some(ExpiresInterval::Days(d)) => u16::from(*d) * 24,
        None => 0,
    }
}

/// Counts lines that look like rules: not empty, not a `!` comment and not
/// the `[Adblock Plus 2.0]` header.
pub fn count_rule_lines(text: &str) -> u32 {
    let count = text
        .lines()
        .map(str::trim)
        .filter(|l| !l.is_empty() && !l.starts_with('!') && !l.starts_with('['))
        .count();
    u32::try_from(count).unwrap_or(u32::MAX)
}

/// A set of filter lists being assembled into an engine.
pub struct OrbFilterSet {
    inner: FilterSet,
}

impl Default for OrbFilterSet {
    fn default() -> Self {
        Self::new()
    }
}

impl OrbFilterSet {
    /// Debug mode is on so matches carry the index of the source list, which
    /// the browser maps to a category (Ads / Trackers / Cookie notices).
    pub fn new() -> Self {
        Self { inner: FilterSet::new(true) }
    }

    /// Adds one list. Invalid UTF-8 is replaced, invalid rules are skipped by
    /// the parser.
    pub fn add_list(&mut self, text: &[u8], permission_bits: u8) -> ListInfo {
        let mut text = String::from_utf8_lossy(text).into_owned();
        // uBO `!#if` blocks: keep only the branches meant for Orbverse
        // (adblock-rust would otherwise load every branch).
        if crate::preprocess::has_directives(&text) {
            text = crate::preprocess::preprocess(&text);
        }
        let rule_lines = count_rule_lines(&text);
        let record = self.inner.add_filter_list(
            text,
            ParseOptions {
                permissions: PermissionMask::from_bits(permission_bits),
                ..ParseOptions::default()
            },
        );
        ListInfo {
            source_index: i32::try_from(record.source_index).unwrap_or(-1),
            rule_lines,
            title: record.metadata.title.unwrap_or_default(),
            homepage: record.metadata.homepage.unwrap_or_default(),
            expires_hours: expires_to_hours(record.metadata.expires.as_ref()),
        }
    }
}

/// One network request, already parsed by the browser.
#[derive(Debug, Clone, Copy)]
pub struct RequestQuery<'a> {
    pub url: &'a str,
    /// Host of `url`.
    pub host: &'a str,
    /// Host of the top-level page (or the initiator), empty if unknown.
    pub source_host: &'a str,
    /// ABP request type: script, image, stylesheet, xmlhttprequest,
    /// sub_frame, media, font, websocket, ping, document, other.
    pub request_type: &'a str,
    pub third_party: bool,
    /// Lower-case HTTP method ("get", "post", ...).
    pub method: &'a str,
}

/// What the browser should do with a request.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct MatchOutcome {
    /// Block the request (a blocking rule matched and no exception applies,
    /// or the rule was `$important`).
    pub block: bool,
    /// A blocking rule matched (even if an exception or the mode cancelled
    /// it).
    pub matched: bool,
    pub important: bool,
    pub exception: bool,
    /// `data:` URL to serve instead of blocking (`$redirect`), or empty.
    pub redirect: String,
    /// URL with parameters removed (`$removeparam`), or empty.
    pub rewritten_url: String,
    /// Source index of the list holding the blocking rule, or -1.
    pub list_index: i32,
    /// The blocking rule came from the custom engine (user rules and
    /// user-added lists) rather than the default lists.
    pub from_custom: bool,
}

/// Cosmetic resources for one page.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct CosmeticOutcome {
    /// Plain CSS selectors to hide with `display: none !important`.
    pub hide_selectors: Vec<String>,
    /// JSON-encoded procedural or action filters (for the content script).
    pub procedural_actions: Vec<String>,
    /// Class/id selectors excepted from generic hiding.
    pub exceptions: Vec<String>,
    /// Scriptlets to run in the page's main world before page scripts.
    pub injected_script: String,
    /// `$generichide`: do not ask for generic selectors.
    pub generichide: bool,
}

/// A compiled filter engine.
pub struct OrbEngine {
    engine: Engine,
}

impl Default for OrbEngine {
    fn default() -> Self {
        Self::new_empty()
    }
}

fn source_index_of(result: &BlockerResult) -> i32 {
    result
        .filter
        .as_ref()
        .and_then(|f| f.source_location.as_ref())
        .and_then(|l| i32::try_from(l.source_index).ok())
        .unwrap_or(-1)
}

impl OrbEngine {
    pub fn new_empty() -> Self {
        Self { engine: Engine::default() }
    }

    pub fn from_filter_set(set: OrbFilterSet) -> Self {
        Self { engine: Engine::new_with_filter_set(set.inner) }
    }

    /// Engine from rule text (tests and the user's custom rules).
    pub fn from_rules(text: &str, permission_bits: u8) -> Self {
        let mut set = OrbFilterSet::new();
        set.add_list(text.as_bytes(), permission_bits);
        Self::from_filter_set(set)
    }

    pub fn serialize(&self) -> Vec<u8> {
        self.engine.serialize()
    }

    /// Replaces this engine's rules with a serialized engine. Returns false
    /// (and leaves an empty engine) if the data is corrupt or from another
    /// adblock-rust version.
    pub fn deserialize(&mut self, bytes: &[u8]) -> bool {
        match self.engine.deserialize(bytes) {
            Ok(()) => true,
            Err(_) => {
                self.engine = Engine::default();
                false
            }
        }
    }

    /// Loads scriptlet and redirect resources (adblock-rust `Resource` list
    /// as JSON). Returns the number loaded, or -1 if the JSON is invalid.
    pub fn use_resources_json(&mut self, json: &str) -> i32 {
        match serde_json::from_str::<Vec<Resource>>(json) {
            Ok(resources) => {
                let n = i32::try_from(resources.len()).unwrap_or(i32::MAX);
                self.engine.use_resources(resources);
                n
            }
            Err(_) => -1,
        }
    }

    fn raw_check(
        &self,
        q: &RequestQuery<'_>,
        url: &str,
        previously_matched_rule: bool,
        force_check_exceptions: bool,
    ) -> BlockerResult {
        let request = adblock::request::Request::new_preparsed(
            url,
            q.host,
            q.source_host,
            q.request_type,
            q.third_party,
            q.method,
        );
        self.engine.check_network_request_subset(
            &request,
            previously_matched_rule,
            force_check_exceptions,
        )
    }

    /// Additional CSP directives for a document or sub-frame response
    /// (`$csp` rules), or empty.
    pub fn csp(&self, q: &RequestQuery<'_>) -> String {
        let request = adblock::request::Request::new_preparsed(
            q.url,
            q.host,
            q.source_host,
            q.request_type,
            q.third_party,
            q.method,
        );
        self.engine.get_csp_directives(&request).unwrap_or_default()
    }

    pub fn cosmetic(&self, url: &str) -> CosmeticOutcome {
        let r = self.engine.url_cosmetic_resources(url);
        let mut hide: Vec<String> = r.hide_selectors.into_iter().collect();
        hide.sort();
        let mut procedural: Vec<String> = r.procedural_actions.into_iter().collect();
        procedural.sort();
        let mut exceptions: Vec<String> = r.exceptions.into_iter().collect();
        exceptions.sort();
        CosmeticOutcome {
            hide_selectors: hide,
            procedural_actions: procedural,
            exceptions,
            injected_script: r.injected_script,
            generichide: r.generichide,
        }
    }

    pub fn hidden_class_id_selectors(
        &self,
        classes: &[String],
        ids: &[String],
        exceptions: &HashSet<String>,
    ) -> Vec<String> {
        self.engine.hidden_class_id_selectors(classes, ids, exceptions)
    }
}

/// Checks a request against the default engine and the custom engine, the
/// way the browser does (docs/ADBLOCK-PLAN.md 3.2):
///
/// * Aggressive mode, or a third-party request: any default-list rule blocks.
/// * Standard mode and a first-party request: only `$important` default-list
///   rules block; exceptions from the default lists still apply.
/// * The custom engine (the user's own rules) always applies in full, and its
///   exceptions can unblock default-list matches.
/// * `$removeparam` comes only from lists the user turned on for it; the
///   rewritten URL is passed on so the custom engine sees the final URL.
pub fn check_engines(
    default: &OrbEngine,
    custom: &OrbEngine,
    q: &RequestQuery<'_>,
    aggressive: bool,
) -> MatchOutcome {
    let mut d = default.raw_check(q, q.url, false, false);
    let d_index = source_index_of(&d);
    // Only `$document` rules match documents, so they always apply in full
    // (security lists, docs/SECURITY-SPEED-PLAN.md 12.3).
    let full_default = aggressive || q.third_party || q.request_type == "document";
    if !full_default && !d.important {
        // Keep only the exception information; the block does not apply to
        // first-party requests in Standard mode.
        d = BlockerResult {
            exception: d.exception.take(),
            rewritten_url: d.rewritten_url.take(),
            ..BlockerResult::default()
        };
    }
    if d.important && d.filter.is_some() {
        return MatchOutcome {
            block: d.redirect.is_none(),
            matched: true,
            important: true,
            exception: d.exception.is_some(),
            redirect: d.redirect.unwrap_or_default(),
            rewritten_url: String::new(),
            list_index: d_index,
            from_custom: false,
        };
    }

    let rewritten = d.rewritten_url.clone();
    let url_for_custom = rewritten.as_deref().unwrap_or(q.url);
    // Force the custom engine to report its exceptions when a default rule
    // matched, so a user's `@@` rule can unblock it.
    let c = custom.raw_check(q, url_for_custom, false, d.filter.is_some());
    let c_index = source_index_of(&c);

    let c_blocks = c.filter.is_some() && (c.exception.is_none() || c.important);
    let d_blocks =
        d.filter.is_some() && d.exception.is_none() && c.exception.is_none();

    let (block, list_index, from_custom) = if c_blocks {
        (true, c_index, true)
    } else if d_blocks {
        (true, d_index, false)
    } else {
        (false, if d.filter.is_some() { d_index } else { c_index }, false)
    };

    let redirect = if block {
        c.redirect.or(d.redirect).unwrap_or_default()
    } else {
        String::new()
    };
    let rewritten_url = if block {
        String::new()
    } else {
        c.rewritten_url.or(rewritten).unwrap_or_default()
    };
    MatchOutcome {
        // A redirect replaces the response instead of failing the request.
        block: block && redirect.is_empty(),
        matched: d.filter.is_some() || c.filter.is_some(),
        important: c.important,
        exception: d.exception.is_some() || c.exception.is_some(),
        redirect,
        rewritten_url,
        list_index,
        from_custom,
    }
}

/// True if `selector` uses a procedural or action operator (`:has-text`,
/// `:upward`, `:remove`, ...), i.e. it is not plain CSS and must not go into
/// a stylesheet.
pub fn is_procedural_selector(selector: &str) -> bool {
    crate::procedural::has_procedural_operator(selector)
}

/// Splits hide selectors into plain CSS (kept) and procedural rules
/// (returned as adblock-rust procedural-filter JSON). Without adblock-rust's
/// `css-validation` feature procedural rules arrive as hide selectors; see
/// `procedural.rs`. Rules that cannot be parsed are dropped.
fn split_procedural(hide: &mut Vec<String>) -> Vec<String> {
    let mut procedural = Vec::new();
    let mut plain = Vec::with_capacity(hide.len());
    for selector in hide.drain(..) {
        if !is_procedural_selector(&selector) {
            plain.push(selector);
        } else if let Some(css) = crate::procedural::rewrite_to_css(&selector) {
            plain.push(css);
        } else if let Some(json) = crate::procedural::procedural_hide_json(&selector) {
            procedural.push(json);
        }
    }
    *hide = plain;
    procedural
}

fn normalize_actions(actions: Vec<String>) -> Vec<String> {
    actions
        .iter()
        .filter_map(|a| crate::procedural::normalize_action_json(a))
        .collect()
}

/// Defines `scriptletGlobals`, which uBlock Origin's scriptlets read
/// (`safeSelf()` reads `scriptletGlobals.bcSecret`, `prevent-xhr` reads
/// `.warOrigin`) and which uBO itself declares around injected scriptlets.
/// adblock-rust leaves it to the embedder; without it the first scriptlet
/// that runs on a page throws a ReferenceError and is lost. The fields stay
/// unset: no logger (`bcSecret`) and no web-accessible resources
/// (`warOrigin`), which the scriptlets handle.
pub const SCRIPTLET_PRELUDE: &str = "const scriptletGlobals = {};\n";

/// Merged cosmetic resources from both engines.
///
/// * Procedural rules (`:has-text`, `:upward`, ... and the `:remove()` /
///   `:style()` actions) apply in both modes: uBlock Origin only accepts them
///   with a hostname, so they are always site-specific fixes (many defuse
///   anti-adblock walls).
/// * Plain hide selectors, `:has()` included, apply in both modes (as in
///   uBO and Brave); the mode only affects network blocking.
pub fn cosmetic_engines(
    default: &OrbEngine,
    custom: &OrbEngine,
    url: &str,
    aggressive: bool,
) -> CosmeticOutcome {
    let mut d = default.cosmetic(url);
    let mut d_procedural = split_procedural(&mut d.hide_selectors);
    // Standard mode used to drop every `:has()` hide rule here. EasyList and
    // uBO write most "Sponsored" card rules with `:has()` (YouTube's feed,
    // search and sidebar cards among them), and uBO and Brave apply them in
    // their default modes, so they now apply in both modes; Standard vs
    // Aggressive only changes first-party network blocking.
    let _ = aggressive;
    d_procedural.extend(normalize_actions(std::mem::take(&mut d.procedural_actions)));
    let mut c = custom.cosmetic(url);
    let mut c_procedural = split_procedural(&mut c.hide_selectors);
    c_procedural.extend(normalize_actions(std::mem::take(&mut c.procedural_actions)));
    let mut hide: Vec<String> = d.hide_selectors;
    hide.extend(c.hide_selectors);
    hide.sort();
    hide.dedup();
    let mut procedural = d_procedural;
    procedural.extend(c_procedural);
    procedural.sort();
    procedural.dedup();
    let mut exceptions = d.exceptions;
    exceptions.extend(c.exceptions);
    exceptions.sort();
    exceptions.dedup();
    let mut script = d.injected_script;
    if !c.injected_script.is_empty() {
        if !script.is_empty() {
            script.push('\n');
        }
        script.push_str(&c.injected_script);
    }
    if !script.is_empty() {
        script.insert_str(0, SCRIPTLET_PRELUDE);
    }
    CosmeticOutcome {
        hide_selectors: hide,
        procedural_actions: procedural,
        exceptions,
        injected_script: script,
        generichide: d.generichide || c.generichide,
    }
}

/// Generic hiding selectors for the classes and ids found on a page.
pub fn hidden_selectors_engines(
    default: &OrbEngine,
    custom: &OrbEngine,
    classes: &[String],
    ids: &[String],
    exceptions: &[String],
) -> Vec<String> {
    let exceptions: HashSet<String> = exceptions.iter().cloned().collect();
    let mut out = default.hidden_class_id_selectors(classes, ids, &exceptions);
    out.extend(custom.hidden_class_id_selectors(classes, ids, &exceptions));
    out.sort();
    out.dedup();
    out
}

/// Version of the adblock-rust crate this bridge is built against. The
/// browser keys its on-disk engine cache with it.
pub fn engine_version() -> &'static str {
    "adblock-rust-0.14.0;orbverse-bridge-1"
}
