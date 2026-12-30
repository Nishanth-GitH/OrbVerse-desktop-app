// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Checks the bundled list snapshot (EasyList + EasyPrivacy) with the bridge:
//! known ad and tracker requests are blocked, common CDNs, fonts, captchas
//! and payment / sign-in hosts are not (docs/ADBLOCK-PLAN.md 7.2).

use std::sync::Once;
use std::time::Instant;

use orbverse_adblock::core::{check_engines, OrbEngine, OrbFilterSet, RequestQuery, PERMISSION_TRUSTED};
use orbverse_adblock::resolver::{install, SimpleResolver};

static INIT: Once = Once::new();

const EASYLIST: &[u8] = include_bytes!("../../resources/default_lists/easylist.txt");
const EASYPRIVACY: &[u8] = include_bytes!("../../resources/default_lists/easyprivacy.txt");
const UNBREAK: &[u8] = include_bytes!("../../resources/default_lists/orbverse_unbreak.txt");

fn engine() -> OrbEngine {
    INIT.call_once(|| {
        install(Box::new(SimpleResolver));
    });
    let mut set = OrbFilterSet::new();
    assert!(set.add_list(EASYLIST, 0).rule_lines > 10_000);
    assert!(set.add_list(EASYPRIVACY, 0).rule_lines > 10_000);
    set.add_list(UNBREAK, PERMISSION_TRUSTED);
    OrbEngine::from_filter_set(set)
}

fn req<'a>(url: &'a str, host: &'a str, ty: &'a str) -> RequestQuery<'a> {
    RequestQuery {
        url,
        host,
        source_host: "news.example",
        request_type: ty,
        third_party: true,
        method: "get",
    }
}

fn host(url: &str) -> &str {
    url.split("://").nth(1).unwrap().split('/').next().unwrap()
}

#[test]
fn bundled_snapshot_blocks_ads_and_allows_essentials() {
    let d = engine();
    let c = OrbEngine::new_empty();
    let blocked = [
        ("https://pagead2.googlesyndication.com/pagead/js/adsbygoogle.js", "script"),
        ("https://securepubads.g.doubleclick.net/tag/js/gpt.js", "script"),
        ("https://www.google-analytics.com/analytics.js", "script"),
        ("https://static.ads-twitter.com/uwt.js", "script"),
        ("https://connect.facebook.net/en_US/fbevents.js", "script"),
    ];
    for (url, ty) in blocked {
        let r = check_engines(&d, &c, &req(url, host(url), ty), false);
        assert!(r.block, "should block {url}: {r:?}");
    }
    let allowed = [
        ("https://fonts.googleapis.com/css2?family=Inter", "stylesheet"),
        ("https://fonts.gstatic.com/s/inter/v12/a.woff2", "font"),
        ("https://cdn.jsdelivr.net/npm/vue@3/dist/vue.global.js", "script"),
        ("https://cdnjs.cloudflare.com/ajax/libs/jquery/3.7.1/jquery.min.js", "script"),
        ("https://js.stripe.com/v3/", "script"),
        ("https://www.google.com/recaptcha/api.js", "script"),
        ("https://challenges.cloudflare.com/turnstile/v0/api.js", "script"),
        ("https://login.microsoftonline.com/common/oauth2/v2.0/authorize", "sub_frame"),
    ];
    for (url, ty) in allowed {
        let r = check_engines(&d, &c, &req(url, host(url), ty), false);
        assert!(!r.block, "must not block {url}: {r:?}");
    }
}

#[test]
fn bundled_snapshot_dat_round_trip_and_speed() {
    let start = Instant::now();
    let d = engine();
    let build = start.elapsed();
    let dat = d.serialize();
    let start = Instant::now();
    let mut loaded = OrbEngine::new_empty();
    assert!(loaded.deserialize(&dat));
    let load = start.elapsed();
    let c = OrbEngine::new_empty();
    let urls = [
        "https://pagead2.googlesyndication.com/pagead/js/adsbygoogle.js",
        "https://news.example/static/app.js",
        "https://cdn.example.net/img/photo.jpg",
        "https://www.google-analytics.com/g/collect?v=2",
    ];
    let start = Instant::now();
    let rounds = 2000;
    for i in 0..rounds {
        let url = urls[i % urls.len()];
        let _ = check_engines(&loaded, &c, &req(url, host(url), "script"), false);
    }
    let per = start.elapsed() / rounds as u32;
    println!(
        "build {:?}, dat {} KiB, load {:?}, check {:?} per request",
        build,
        dat.len() / 1024,
        load,
        per
    );
    let r = check_engines(&loaded, &c, &req(urls[0], host(urls[0]), "script"), false);
    assert!(r.block);
}

const EASYLIST_COOKIE: &[u8] = include_bytes!("../../resources/default_lists/easylist_cookie.txt");

#[test]
fn bundled_cookie_list_parses_and_hides_banners() {
    INIT.call_once(|| {
        install(Box::new(SimpleResolver));
    });
    let mut set = OrbFilterSet::new();
    let info = set.add_list(EASYLIST_COOKIE, 0);
    assert!(info.rule_lines > 5_000, "{info:?}");
    assert_eq!(info.expires_hours, 96, "{info:?}");
    let d = OrbEngine::from_filter_set(set);
    let c = OrbEngine::new_empty();
    // Generic cookie-banner scripts are blocked as third-party requests.
    let url = "https://cdn.example/js/cookie-banner.js";
    let r = check_engines(&d, &c, &req(url, host(url), "script"), false);
    assert!(r.block, "{r:?}");
    // The engine survives a DAT round trip.
    let mut back = OrbEngine::new_empty();
    assert!(back.deserialize(&d.serialize()));
}

#[test]
fn orbverse_list_youtube_safety_net() {
    // The Orbverse list's YouTube rules (docs/ADBLOCK-PLAN.md 3.5) parse with
    // adblock-rust 0.14 and resolve to scriptlets, hide rules and blocks.
    INIT.call_once(|| {
        install(Box::new(SimpleResolver));
    });
    let mut set = OrbFilterSet::new();
    set.add_list(UNBREAK, PERMISSION_TRUSTED);
    let mut d = OrbEngine::from_filter_set(set);
    assert_eq!(d.use_resources_json(r#"[{"name": "set-constant.js", "aliases": [], "kind": {"mime": "application/javascript"}, "content": "ZnVuY3Rpb24gc2V0Q29uc3RhbnQoYSA9ICcnLCBiID0gJycpIHsgd2luZG93Ll9fc2V0ID0gYTsgfQ=="}, {"name": "json-prune-fetch-response.js", "aliases": [], "kind": {"mime": "application/javascript"}, "content": "ZnVuY3Rpb24ganNvblBydW5lRmV0Y2hSZXNwb25zZShhID0gJycpIHsgd2luZG93Ll9fZiA9IGE7IH0="}, {"name": "json-prune-xhr-response.js", "aliases": [], "kind": {"mime": "application/javascript"}, "content": "ZnVuY3Rpb24ganNvblBydW5lWGhyUmVzcG9uc2UoYSA9ICcnKSB7IHdpbmRvdy5fX3ggPSBhOyB9"}]"#), 3);
    let c = OrbEngine::new_empty();
    let cos = orbverse_adblock::core::cosmetic_engines(
        &d, &c, "https://www.youtube.com/watch?v=abc", true);
    let s = &cos.injected_script;
    assert!(s.contains("setConstant(\"ytInitialPlayerResponse.adPlacements\", \"undefined\")"), "{s}");
    assert!(s.contains("jsonPruneFetchResponse("), "{s}");
    assert!(s.contains("jsonPruneXhrResponse("), "{s}");
    for sel in ["ytd-ad-slot-renderer", "ytd-player-legacy-desktop-watch-ads-renderer", "#masthead-ad"] {
        assert!(cos.hide_selectors.contains(&sel.to_string()), "{sel}: {:?}", cos.hide_selectors);
    }
    let q = RequestQuery {
        url: "https://www.youtube.com/api/stats/ads?ver=2",
        host: "www.youtube.com",
        source_host: "www.youtube.com",
        request_type: "xmlhttprequest",
        third_party: false,
        method: "get",
    };
    // youtube.com is always Aggressive, so first-party rules apply.
    assert!(check_engines(&d, &c, &q, true).block);
    let other = orbverse_adblock::core::cosmetic_engines(&d, &c, "https://example.com/", true);
    assert!(other.injected_script.is_empty());
}

#[test]
fn youtube_core_requests_allowed_ads_blocked_in_both_modes() {
    // Bundled EasyList + EasyPrivacy + Orbverse list, page www.youtube.com.
    // youtube.com is always checked as Aggressive by the browser
    // (UseAggressive); the Standard column guards against a regression if
    // that ever changes.
    let d = engine();
    let c = OrbEngine::new_empty();
    let core = [
        ("https://www.youtube.com/s/desktop/1a2b/jsbin/desktop_polymer.vflset/desktop_polymer.js", "script"),
        ("https://www.youtube.com/s/player/1a2b3c4d/player_ias.vflset/en_US/base.js", "script"),
        ("https://www.youtube.com/youtubei/v1/player?prettyPrint=false", "xmlhttprequest"),
        ("https://www.youtube.com/youtubei/v1/next?prettyPrint=false", "xmlhttprequest"),
        ("https://www.youtube.com/youtubei/v1/browse?prettyPrint=false", "xmlhttprequest"),
        ("https://www.youtube.com/watch?v=ZvhrHDqsVek", "xmlhttprequest"),
        ("https://www.youtube.com/sw.js", "script"),
        ("https://www.youtube.com/iframe_api", "script"),
        ("https://rr3---sn-abc.googlevideo.com/videoplayback?expire=1767225600&itag=243", "xmlhttprequest"),
        ("https://i.ytimg.com/vi/ZvhrHDqsVek/hqdefault.jpg", "image"),
        ("https://yt3.ggpht.com/abc=s88-c-k", "image"),
        ("https://fonts.gstatic.com/s/roboto/v30/x.woff2", "font"),
        ("https://accounts.google.com/ServiceLogin", "sub_frame"),
    ];
    let ads = [
        ("https://www.youtube.com/api/stats/ads?ver=2", "xmlhttprequest"),
        ("https://www.youtube.com/pagead/adview?ai=x", "xmlhttprequest"),
        ("https://www.youtube.com/get_midroll_info?ei=x", "xmlhttprequest"),
    ];
    for aggressive in [false, true] {
        for (url, ty) in core {
            let h = host(url);
            let q = RequestQuery {
                url,
                host: h,
                source_host: "www.youtube.com",
                request_type: ty,
                third_party: !h.ends_with("youtube.com"),
                method: "get",
            };
            let r = check_engines(&d, &c, &q, aggressive);
            assert!(!r.block && r.redirect.is_empty() && r.rewritten_url.is_empty(),
                    "core YouTube request must load (aggressive={aggressive}): {url} {r:?}");
        }
        for (url, ty) in ads {
            let q = RequestQuery {
                url,
                host: host(url),
                source_host: "www.youtube.com",
                request_type: ty,
                third_party: false,
                method: "get",
            };
            // First-party: only blocked in Aggressive (which youtube.com
            // always gets).
            assert_eq!(check_engines(&d, &c, &q, aggressive).block, aggressive, "{url}");
        }
    }
}
