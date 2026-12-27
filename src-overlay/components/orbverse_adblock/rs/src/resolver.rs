// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Domain (eTLD+1) resolution for adblock-rust.
//!
//! adblock-rust is built without its embedded public-suffix list. Inside
//! Chromium the resolver calls `net::registry_controlled_domains` (see
//! `ffi.rs`); tests install [`SimpleResolver`].

use adblock::url_parser::ResolvesDomain;

/// Small resolver for tests: knows a handful of multi-label public suffixes
/// and otherwise takes the last two labels.
pub struct SimpleResolver;

const MULTI_LABEL_SUFFIXES: &[&str] =
    &["co.uk", "org.uk", "com.au", "co.jp", "github.io", "blogspot.com", "co.in"];

impl ResolvesDomain for SimpleResolver {
    fn get_host_domain(&self, host: &str) -> (usize, usize) {
        let host_trimmed = host.trim_end_matches('.');
        let labels: Vec<&str> = host_trimmed.split('.').collect();
        if labels.len() < 2 || host_trimmed.parse::<std::net::IpAddr>().is_ok() {
            return (0, host.len());
        }
        let suffix_labels = MULTI_LABEL_SUFFIXES
            .iter()
            .find(|s| host_trimmed.ends_with(&format!(".{s}")))
            .map(|s| s.split('.').count())
            .unwrap_or(1);
        if labels.len() <= suffix_labels {
            return (0, host.len());
        }
        let keep = suffix_labels + 1;
        let domain: usize = labels[labels.len() - keep..].iter().map(|l| l.len()).sum::<usize>()
            + (keep - 1);
        (host_trimmed.len() - domain, host_trimmed.len())
    }
}

/// Installs a resolver once per process. Returns false if one was already
/// installed (that is not an error: the first one wins).
pub fn install(resolver: Box<dyn ResolvesDomain>) -> bool {
    adblock::url_parser::set_domain_resolver(resolver).is_ok()
}
