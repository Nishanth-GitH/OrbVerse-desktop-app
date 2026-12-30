// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Tests for the Orbverse adblock bridge. Run with `cargo test` (no Chromium
//! needed). Cases follow docs/ADBLOCK-PLAN.md 7.1 / 7.2.

use std::sync::Once;

use orbverse_adblock::core::{
    check_engines, cosmetic_engines, count_rule_lines, hidden_selectors_engines, read_list_info,
    MatchOutcome, OrbEngine, OrbFilterSet, RequestQuery, PERMISSION_TRUSTED, SCRIPTLET_PRELUDE,
};
use orbverse_adblock::resolver::{install, SimpleResolver};

static INIT: Once = Once::new();

fn init() {
    INIT.call_once(|| {
        install(Box::new(SimpleResolver));
    });
}

const ADS: &str = "[Adblock Plus 2.0]
! Title: Test ads
! Expires: 4 days
||ads.example^
||tracker.example^$third-party
||firstparty-ads.example^$important
/banner/ad-
@@||ads.example/allowed.js
||cdn.example/redirect-me.js$script,redirect=noopjs
##.ad-banner
example.com##.site-ad
example.com#@#.not-an-ad
example.com##div:has(> .sponsored)
example.com##.promo:has-text(Sponsored)
###top-ad
";

const PRIVACY: &str = "! Title: Test privacy
||metrics.example^
||collect.example^$ping,xmlhttprequest
$removeparam=utm_source
";

fn host_of(url: &str) -> &str {
    let rest = url.split("://").nth(1).unwrap_or(url);
    rest.split(['/', ':', '?']).next().unwrap_or(rest)
}

fn registrable(host: &str) -> String {
    let labels: Vec<&str> = host.split('.').collect();
    if labels.len() <= 2 {
        host.to_string()
    } else {
        labels[labels.len() - 2..].join(".")
    }
}

fn q<'a>(url: &'a str, source: &'a str, ty: &'a str) -> RequestQuery<'a> {
    let host = host_of(url);
    let source_host = host_of(source);
    RequestQuery {
        url,
        host,
        source_host,
        request_type: ty,
        third_party: registrable(host) != registrable(source_host),
        method: "get",
    }
}

fn engines() -> (OrbEngine, OrbEngine) {
    init();
    let mut set = OrbFilterSet::new();
    let a = set.add_list(ADS.as_bytes(), 0);
    let p = set.add_list(PRIVACY.as_bytes(), 0);
    assert_eq!(a.source_index, 0);
    assert_eq!(p.source_index, 1);
    (OrbEngine::from_filter_set(set), OrbEngine::new_empty())
}

fn check(d: &OrbEngine, c: &OrbEngine, url: &str, src: &str, ty: &str, aggr: bool) -> MatchOutcome {
    check_engines(d, c, &q(url, src, ty), aggr)
}

#[test]
fn list_metadata() {
    let info = read_list_info(ADS);
    assert_eq!(info.title, "Test ads");
    assert_eq!(info.expires_hours, 96);
    assert_eq!(count_rule_lines("! c\n\n[Adblock Plus 2.0]\n||a^\n##.b\n"), 2);
    let none = read_list_info("||a^\n");
    assert_eq!(none.expires_hours, 0);
    assert_eq!(none.title, "");
}

#[test]
fn third_party_ad_is_blocked_in_both_modes() {
    let (d, c) = engines();
    for aggr in [false, true] {
        let r = check(&d, &c, "https://ads.example/x.js", "https://news.test/", "script", aggr);
        assert!(r.block, "aggressive={aggr}: {r:?}");
        assert_eq!(r.list_index, 0);
        assert!(!r.from_custom);
    }
}

#[test]
fn image_from_tracker_list_reports_privacy_index() {
    let (d, c) = engines();
    let r = check(&d, &c, "https://metrics.example/p.gif", "https://news.test/", "image", false);
    assert!(r.block);
    assert_eq!(r.list_index, 1);
}

#[test]
fn exception_rule_allows() {
    let (d, c) = engines();
    let r = check(&d, &c, "https://ads.example/allowed.js", "https://news.test/", "script", true);
    assert!(!r.block);
    assert!(r.exception);
    assert!(r.matched);
}

#[test]
fn first_party_blocked_only_in_aggressive_mode() {
    let (d, c) = engines();
    let std = check(&d, &c, "https://news.test/banner/ad-1.png", "https://news.test/", "image", false);
    assert!(!std.block, "standard mode must not block first-party: {std:?}");
    let aggr = check(&d, &c, "https://news.test/banner/ad-1.png", "https://news.test/", "image", true);
    assert!(aggr.block);
}

#[test]
fn important_rule_blocks_first_party_in_standard() {
    let (d, c) = engines();
    let r = check(
        &d,
        &c,
        "https://firstparty-ads.example/a.js",
        "https://www.firstparty-ads.example/",
        "script",
        false,
    );
    assert!(r.block, "{r:?}");
    assert!(r.important);
}

#[test]
fn third_party_option_is_respected() {
    let (d, c) = engines();
    let third = check(&d, &c, "https://tracker.example/t.js", "https://news.test/", "script", false);
    assert!(third.block);
    let first =
        check(&d, &c, "https://tracker.example/t.js", "https://www.tracker.example/", "script", true);
    assert!(!first.block);
}

#[test]
fn clean_requests_are_allowed() {
    let (d, c) = engines();
    for (url, ty) in [
        ("https://cdn.jsdelivr.net/npm/lib.js", "script"),
        ("https://js.stripe.com/v3/", "script"),
        ("https://login.microsoftonline.com/common/oauth2", "sub_frame"),
        ("https://news.test/article.css", "stylesheet"),
    ] {
        let r = check(&d, &c, url, "https://news.test/", ty, true);
        assert!(!r.block && !r.matched, "{url}: {r:?}");
        assert_eq!(r.list_index, -1);
    }
}

#[test]
fn custom_rules_block_and_unblock() {
    let (d, _) = engines();
    let custom = OrbEngine::from_rules(
        "||mine.example^\n@@||metrics.example/ok.gif\nnews.test##.my-promo\n",
        PERMISSION_TRUSTED,
    );
    let r = check(&d, &custom, "https://mine.example/a.js", "https://news.test/", "script", false);
    assert!(r.block);
    assert!(r.from_custom);
    let r =
        check(&d, &custom, "https://metrics.example/ok.gif", "https://news.test/", "image", false);
    assert!(!r.block, "user exception must unblock default match: {r:?}");
    let cos = cosmetic_engines(&d, &custom, "https://news.test/page", false);
    assert!(cos.hide_selectors.contains(&".my-promo".to_string()));
}

#[test]
fn removeparam_rewrites_url() {
    let (d, c) = engines();
    let r = check(
        &d,
        &c,
        "https://shop.test/item?id=1&utm_source=mail",
        "https://news.test/",
        "xmlhttprequest",
        true,
    );
    assert!(!r.block);
    assert_eq!(r.rewritten_url, "https://shop.test/item?id=1");
}

#[test]
fn redirect_uses_resources() {
    let (mut d, c) = engines();
    let resources = r#"[{"name":"noop.js","aliases":["noopjs"],
        "kind":{"mime":"application/javascript"},"content":"KGZ1bmN0aW9uKCl7fSkoKTs="}]"#;
    assert_eq!(d.use_resources_json(resources), 1);
    assert_eq!(d.use_resources_json("not json"), -1);
    let r = check(&d, &c, "https://cdn.example/redirect-me.js", "https://news.test/", "script", false);
    assert!(!r.block, "a redirect replaces the response: {r:?}");
    assert!(r.redirect.starts_with("data:application/javascript;base64,"), "{r:?}");
}

#[test]
fn cosmetic_standard_vs_aggressive() {
    let (d, c) = engines();
    let std = cosmetic_engines(&d, &c, "https://example.com/", false);
    assert!(std.hide_selectors.contains(&".site-ad".to_string()));
    // `:has()` card rules apply in Standard too (uBO / Brave behaviour).
    assert!(std.hide_selectors.contains(&"div:has(> .sponsored)".to_string()), "{std:?}");
    assert!(std.exceptions.contains(&".not-an-ad".to_string()));
    let aggr = cosmetic_engines(&d, &c, "https://example.com/", true);
    assert!(aggr.hide_selectors.contains(&"div:has(> .sponsored)".to_string()), "{aggr:?}");
    // Without adblock-rust's css-validation feature, procedural operators
    // arrive as selectors; the bridge moves them out of the stylesheet list
    // into procedural filters (both modes: they are site-specific).
    for out in [&std, &aggr] {
        assert!(!out.hide_selectors.iter().any(|s| s.contains(":has-text(")), "{out:?}");
        assert!(
            out.procedural_actions.iter().any(|p| p.contains("\"has-text\"")
                && p.contains("Sponsored")),
            "{out:?}"
        );
    }
    let other = cosmetic_engines(&d, &c, "https://other.test/", true);
    assert!(!other.hide_selectors.contains(&".site-ad".to_string()));
}

#[test]
fn procedural_operator_detection() {
    use orbverse_adblock::core::is_procedural_selector;
    assert!(is_procedural_selector(".a:has-text(x)"));
    assert!(is_procedural_selector("div:-abp-contains(ad)"));
    assert!(is_procedural_selector("div:upward(2)"));
    assert!(is_procedural_selector("div:remove()"));
    assert!(is_procedural_selector("div:style(display: none)"));
    assert!(!is_procedural_selector("div:has(> .ad)"));
    assert!(!is_procedural_selector("a[href^=\"https://ads\"]"));
    assert!(!is_procedural_selector("div:not(.x):nth-child(2)"));
}

#[test]
fn generic_selectors_for_classes_and_ids() {
    let (d, c) = engines();
    let classes = vec!["ad-banner".to_string(), "content".to_string(), "not-an-ad".to_string()];
    let ids = vec!["top-ad".to_string()];
    let out = hidden_selectors_engines(&d, &c, &classes, &ids, &[]);
    assert!(out.contains(&".ad-banner".to_string()), "{out:?}");
    assert!(out.contains(&"#top-ad".to_string()), "{out:?}");
    assert!(!out.contains(&".content".to_string()));
    let excepted = hidden_selectors_engines(&d, &c, &classes, &ids, &[".ad-banner".to_string()]);
    assert!(!excepted.contains(&".ad-banner".to_string()));
}

#[test]
fn scriptlets_respect_trust() {
    init();
    let resources = r#"[
      {"name":"set-constant.js","aliases":["set.js"],"kind":"template",
       "content":"KCgpPT57d2luZG93Wyd7ezF9fSddPSd7ezJ9fSc7fSkoKTs="},
      {"name":"trusted-set.js","kind":"template","permission":1,
       "content":"KCgpPT57d2luZG93Wyd7ezF9fSddPSd7ezJ9fSc7fSkoKTs="}
    ]"#;
    let rules = "example.com##+js(set, adsBlocked, true)\nexample.com##+js(trusted-set, x, y)\n";
    let mut untrusted = OrbEngine::from_rules(rules, 0);
    assert_eq!(untrusted.use_resources_json(resources), 2);
    let mut trusted = OrbEngine::from_rules(rules, PERMISSION_TRUSTED);
    trusted.use_resources_json(resources);
    let empty = OrbEngine::new_empty();
    let u = cosmetic_engines(&untrusted, &empty, "https://example.com/", false);
    assert!(u.injected_script.contains("adsBlocked"), "{u:?}");
    assert!(!u.injected_script.contains("'x'"), "untrusted list ran a trusted scriptlet: {u:?}");
    let t = cosmetic_engines(&trusted, &empty, "https://example.com/", false);
    assert!(t.injected_script.contains("'x'"), "{t:?}");
}

#[test]
fn serialize_round_trip_keeps_rules_and_list_index() {
    let (d, c) = engines();
    let bytes = d.serialize();
    assert!(!bytes.is_empty());
    let mut loaded = OrbEngine::new_empty();
    assert!(loaded.deserialize(&bytes));
    let r = check(&loaded, &c, "https://metrics.example/p.gif", "https://news.test/", "image", false);
    assert!(r.block);
    assert_eq!(r.list_index, 1, "source index must survive the DAT cache");
    let cos = cosmetic_engines(&loaded, &c, "https://example.com/", false);
    assert!(cos.hide_selectors.contains(&".site-ad".to_string()));

    let mut broken = OrbEngine::new_empty();
    assert!(!broken.deserialize(b"definitely not a dat file"));
    assert!(!broken.deserialize(&bytes[..bytes.len() / 2]));
    let r = check(&broken, &c, "https://ads.example/x.js", "https://news.test/", "script", true);
    assert!(!r.block, "a failed load leaves an empty engine");
}

#[test]
fn document_rules_for_security_lists() {
    init();
    // Security lists (docs/SECURITY-SPEED-PLAN.md 12.3) use $document rules.
    let mut set = OrbFilterSet::new();
    set.add_list(b"||ads.example^\n", 0);
    set.add_list(b"||phish.example^$document\n", 0);
    let d = OrbEngine::from_filter_set(set);
    let c = OrbEngine::new_empty();
    // Documents are always checked fully, also in Standard mode.
    let r = check(&d, &c, "https://phish.example/login", "https://phish.example/login", "document", false);
    assert!(r.matched, "{r:?}");
    assert_eq!(r.list_index, 1);
}

#[test]
fn invalid_utf8_and_junk_do_not_panic() {
    init();
    let mut set = OrbFilterSet::new();
    let info = set.add_list(b"||ok.example^\n\xff\xfe garbage $$$ ##\n||[\n", 0);
    assert!(info.rule_lines >= 1);
    let d = OrbEngine::from_filter_set(set);
    let c = OrbEngine::new_empty();
    let r = check(&d, &c, "https://ok.example/a", "https://news.test/", "image", false);
    assert!(r.block);
    let cos = cosmetic_engines(&d, &c, "not a url", false);
    assert!(cos.hide_selectors.is_empty());
}

#[test]
fn procedural_actions_are_normalized() {
    let c = OrbEngine::from_rules(
        "example.com##.box:has-text(Ad):upward(2):remove()\n\
         example.com##.x:-abp-has(.ad)\n\
         example.com##.y:others()\n\
         example.com##.z:style(color: red)\n",
        PERMISSION_TRUSTED,
    );
    let d = OrbEngine::new_empty();
    let out = cosmetic_engines(&d, &c, "https://example.com/", false);
    assert!(out.hide_selectors.contains(&".x:has(.ad)".to_string()), "{out:?}");
    assert!(!out.hide_selectors.iter().any(|s| s.contains("others")), "{out:?}");
    let remove = out
        .procedural_actions
        .iter()
        .find(|p| p.contains("remove"))
        .unwrap_or_else(|| panic!("{out:?}"));
    let v: serde_json::Value = serde_json::from_str(remove).unwrap();
    assert_eq!(v["selector"][0]["arg"], ".box");
    assert_eq!(v["selector"][1]["type"], "has-text");
    assert_eq!(v["selector"][2]["type"], "upward");
    assert!(out.procedural_actions.iter().any(|p| p.contains("color: red")), "{out:?}");
}

#[test]
fn scriptlets_define_scriptlet_globals() {
    // uBO's function-style scriptlets read `scriptletGlobals` (safeSelf());
    // the bridge must declare it before the scriptlets (core.rs).
    init();
    let resources = r#"[{"name": "safe-self.fn", "aliases": [], "kind": {"mime": "fn/javascript"}, "content": "ZnVuY3Rpb24gc2FmZVNlbGYoKSB7CiAgICBpZiAoIHNhZmVTZWxmLnNhZmUgKSB7IHJldHVybiBzYWZlU2VsZi5zYWZlOyB9CiAgICBjb25zdCBzYWZlID0ge307CiAgICBzYWZlU2VsZi5zYWZlID0gc2FmZTsKICAgIGlmICggc2NyaXB0bGV0R2xvYmFscy5iY1NlY3JldCA9PT0gdW5kZWZpbmVkICkgeyByZXR1cm4gc2FmZTsgfQogICAgcmV0dXJuIHNhZmU7Cn0K"}, {"name": "json-prune.js", "aliases": [], "kind": {"mime": "application/javascript"}, "content": "ZnVuY3Rpb24ganNvblBydW5lKHBhdGhzID0gJycpIHsKICAgIGNvbnN0IHNhZmUgPSBzYWZlU2VsZigpOwogICAgd2luZG93Ll9fcHJ1bmVkID0gcGF0aHM7Cn0K", "dependencies": ["safe-self.fn"]}]"#;
    let rules = "youtube.com##+js(json-prune, playerResponse.adPlacements adPlacements)\n";
    let mut d = OrbEngine::from_rules(rules, 0);
    assert_eq!(d.use_resources_json(resources), 2);
    let c = OrbEngine::new_empty();
    let cos = cosmetic_engines(&d, &c, "https://www.youtube.com/watch?v=x", true);
    assert!(cos.injected_script.starts_with(SCRIPTLET_PRELUDE), "{}", cos.injected_script);
    assert!(cos.injected_script.contains("function safeSelf"));
    assert!(cos.injected_script.contains("jsonPrune(\"playerResponse.adPlacements adPlacements\")"));
    // No scriptlets, no prelude.
    let none = cosmetic_engines(&d, &c, "https://example.com/", true);
    assert!(none.injected_script.is_empty());
}

#[test]
fn ubo_if_directives_keep_only_orbverse_branches() {
    init();
    let list = "!#if cap_html_filtering\nexample.com##^script:has-text(ads)\n||html-branch.example^\n!#else\n||scriptlet-branch.example^\n!#endif\n!#if ext_ubol\n||ubol-only.example^\n!#endif\n!#if env_chromium\n||chromium-only.example^\n!#endif\n";
    let d = OrbEngine::from_rules(list, PERMISSION_TRUSTED);
    let c = OrbEngine::new_empty();
    let blocked = |host: &str| {
        let url = format!("https://{host}/a.js");
        check(&d, &c, &url, "https://news.test/", "script", true).block
    };
    assert!(blocked("scriptlet-branch.example"));
    assert!(blocked("chromium-only.example"));
    assert!(!blocked("html-branch.example"));
    assert!(!blocked("ubol-only.example"));
}
