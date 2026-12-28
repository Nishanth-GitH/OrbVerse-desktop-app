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
