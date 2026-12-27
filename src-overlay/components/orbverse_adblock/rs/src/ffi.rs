// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! cxx bridge used by Chromium. C++ includes the generated header
//! "components/orbverse_adblock/rs/src/ffi.rs.h". All logic is in `core`.
//!
//! The engine types are not thread-safe (adblock-rust `single-thread`
//! feature): C++ creates, uses and destroys them on one sequence.

use crate::core::{self, OrbEngine, OrbFilterSet, RequestQuery};
use adblock::url_parser::ResolvesDomain;
use cxx::{let_cxx_string, CxxString, CxxVector};

pub struct FilterSet(OrbFilterSet);
pub struct Engine(OrbEngine);

#[allow(unsafe_op_in_unsafe_fn)]
#[cxx::bridge(namespace = "orbverse_adblock")]
mod bridge {
    struct DomainPosition {
        start: u32,
        end: u32,
    }

    struct ListInfo {
        source_index: i32,
        rule_lines: u32,
        title: String,
        homepage: String,
        expires_hours: u16,
    }

    struct MatchResult {
        block: bool,
        matched: bool,
        important: bool,
        exception: bool,
        redirect: String,
        rewritten_url: String,
        list_index: i32,
        from_custom: bool,
    }

    struct CosmeticResult {
        hide_selectors: Vec<String>,
        procedural_actions: Vec<String>,
        exceptions: Vec<String>,
        injected_script: String,
        generichide: bool,
    }

    extern "Rust" {
        type FilterSet;
        type Engine;

        fn new_filter_set() -> Box<FilterSet>;
        /// Adds a list; `permission_bits` is 0 or 0xff (trusted).
        fn add_list(self: &mut FilterSet, text: &[u8], permission_bits: u8) -> ListInfo;
        fn read_list_info(text: &[u8]) -> ListInfo;

        fn new_empty_engine() -> Box<Engine>;
        fn engine_from_filter_set(set: Box<FilterSet>) -> Box<Engine>;
        fn engine_from_rules(text: &[u8], permission_bits: u8) -> Box<Engine>;
        fn serialize(self: &Engine) -> Vec<u8>;
        fn deserialize(self: &mut Engine, bytes: &[u8]) -> bool;
        /// Returns the number of resources loaded, or -1 for invalid JSON.
        fn use_resources_json(self: &mut Engine, json: &CxxString) -> i32;

        fn check_engines(
            default_engine: &Engine,
            custom_engine: &Engine,
            url: &CxxString,
            host: &CxxString,
            source_host: &CxxString,
            request_type: &CxxString,
            third_party: bool,
            method: &CxxString,
            aggressive: bool,
        ) -> MatchResult;

        fn csp_engines(
            default_engine: &Engine,
            custom_engine: &Engine,
            url: &CxxString,
            host: &CxxString,
            source_host: &CxxString,
            request_type: &CxxString,
            third_party: bool,
        ) -> String;

        fn cosmetic_engines(
            default_engine: &Engine,
            custom_engine: &Engine,
            url: &CxxString,
            aggressive: bool,
        ) -> CosmeticResult;

        fn hidden_selectors_engines(
            default_engine: &Engine,
            custom_engine: &Engine,
            classes: &CxxVector<CxxString>,
            ids: &CxxVector<CxxString>,
            exceptions: &CxxVector<CxxString>,
        ) -> Vec<String>;

        /// Installs the Chromium-backed domain resolver. Call once, early.
        fn set_domain_resolver() -> bool;
        fn engine_version() -> String;
    }

    unsafe extern "C++" {
        include!("components/orbverse_adblock/core/domain_resolver.h");

        /// net::registry_controlled_domains based eTLD+1 lookup.
        fn resolve_domain_position(host: &CxxString) -> DomainPosition;
    }
}

use bridge::{CosmeticResult, DomainPosition, ListInfo, MatchResult};

fn to_list_info(i: core::ListInfo) -> ListInfo {
    ListInfo {
        source_index: i.source_index,
        rule_lines: i.rule_lines,
        title: i.title,
        homepage: i.homepage,
        expires_hours: i.expires_hours,
    }
}

fn new_filter_set() -> Box<FilterSet> {
    Box::new(FilterSet(OrbFilterSet::new()))
}

impl FilterSet {
    fn add_list(&mut self, text: &[u8], permission_bits: u8) -> ListInfo {
        to_list_info(self.0.add_list(text, permission_bits))
    }
}

fn read_list_info(text: &[u8]) -> ListInfo {
    to_list_info(core::read_list_info(&String::from_utf8_lossy(text)))
}

fn new_empty_engine() -> Box<Engine> {
    Box::new(Engine(OrbEngine::new_empty()))
}

fn engine_from_filter_set(set: Box<FilterSet>) -> Box<Engine> {
    let FilterSet(inner) = *set;
    Box::new(Engine(OrbEngine::from_filter_set(inner)))
}

fn engine_from_rules(text: &[u8], permission_bits: u8) -> Box<Engine> {
    Box::new(Engine(OrbEngine::from_rules(&String::from_utf8_lossy(text), permission_bits)))
}

impl Engine {
    fn serialize(&self) -> Vec<u8> {
        self.0.serialize()
    }

    fn deserialize(&mut self, bytes: &[u8]) -> bool {
        self.0.deserialize(bytes)
    }

    fn use_resources_json(&mut self, json: &CxxString) -> i32 {
        match json.to_str() {
            Ok(s) => self.0.use_resources_json(s),
            Err(_) => -1,
        }
    }
}

/// Lossy view of a C++ string; Chromium only passes valid UTF-8 (URLs and
/// hosts are ASCII after GURL canonicalisation).
fn s(value: &CxxString) -> std::borrow::Cow<'_, str> {
    value.to_string_lossy()
}

#[allow(clippy::too_many_arguments)]
fn check_engines(
    default_engine: &Engine,
    custom_engine: &Engine,
    url: &CxxString,
    host: &CxxString,
    source_host: &CxxString,
    request_type: &CxxString,
    third_party: bool,
    method: &CxxString,
    aggressive: bool,
) -> MatchResult {
    let (url, host, source_host, request_type, method) =
        (s(url), s(host), s(source_host), s(request_type), s(method));
    let q = RequestQuery {
        url: &url,
        host: &host,
        source_host: &source_host,
        request_type: &request_type,
        third_party,
        method: &method,
    };
    let r = core::check_engines(&default_engine.0, &custom_engine.0, &q, aggressive);
    MatchResult {
        block: r.block,
        matched: r.matched,
        important: r.important,
        exception: r.exception,
        redirect: r.redirect,
        rewritten_url: r.rewritten_url,
        list_index: r.list_index,
        from_custom: r.from_custom,
    }
}

fn csp_engines(
    default_engine: &Engine,
    custom_engine: &Engine,
    url: &CxxString,
    host: &CxxString,
    source_host: &CxxString,
    request_type: &CxxString,
    third_party: bool,
) -> String {
    let (url, host, source_host, request_type) =
        (s(url), s(host), s(source_host), s(request_type));
    let q = RequestQuery {
        url: &url,
        host: &host,
        source_host: &source_host,
        request_type: &request_type,
        third_party,
        method: "get",
    };
    let a = default_engine.0.csp(&q);
    let b = custom_engine.0.csp(&q);
    match (a.is_empty(), b.is_empty()) {
        (true, _) => b,
        (_, true) => a,
        _ => format!("{a},{b}"),
    }
}

fn cosmetic_engines(
    default_engine: &Engine,
    custom_engine: &Engine,
    url: &CxxString,
    aggressive: bool,
) -> CosmeticResult {
    let r = core::cosmetic_engines(&default_engine.0, &custom_engine.0, &s(url), aggressive);
    CosmeticResult {
        hide_selectors: r.hide_selectors,
        procedural_actions: r.procedural_actions,
        exceptions: r.exceptions,
        injected_script: r.injected_script,
        generichide: r.generichide,
    }
}

fn to_strings(v: &CxxVector<CxxString>) -> Vec<String> {
    v.iter().map(|x| x.to_string_lossy().into_owned()).collect()
}

fn hidden_selectors_engines(
    default_engine: &Engine,
    custom_engine: &Engine,
    classes: &CxxVector<CxxString>,
    ids: &CxxVector<CxxString>,
    exceptions: &CxxVector<CxxString>,
) -> Vec<String> {
    core::hidden_selectors_engines(
        &default_engine.0,
        &custom_engine.0,
        &to_strings(classes),
        &to_strings(ids),
        &to_strings(exceptions),
    )
}

struct ChromiumResolver;

impl ResolvesDomain for ChromiumResolver {
    fn get_host_domain(&self, host: &str) -> (usize, usize) {
        let_cxx_string!(host_cxx = host);
        let DomainPosition { start, end } = bridge::resolve_domain_position(&host_cxx);
        let (start, end) = (start as usize, end as usize);
        if start <= end && end <= host.len() {
            (start, end)
        } else {
            (0, host.len())
        }
    }
}

fn set_domain_resolver() -> bool {
    crate::resolver::install(Box::new(ChromiumResolver))
}

fn engine_version() -> String {
    core::engine_version().to_string()
}
