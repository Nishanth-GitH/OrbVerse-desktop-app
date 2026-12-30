// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Orbverse ad blocker: bridge between Chromium (C++) and adblock-rust.
//!
//! `core` holds the logic and is tested with `cargo test`; `ffi` (built only
//! with the `cxx` feature, i.e. inside Chromium) exposes it to C++.

pub mod core;
pub mod preprocess;
pub mod procedural;
pub mod resolver;

#[cfg(feature = "cxx")]
mod ffi;
