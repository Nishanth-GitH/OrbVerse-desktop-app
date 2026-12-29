// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef THIRD_PARTY_BLINK_RENDERER_CORE_ORBVERSE_ORBVERSE_FARBLING_H_
#define THIRD_PARTY_BLINK_RENDERER_CORE_ORBVERSE_ORBVERSE_FARBLING_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "base/containers/span.h"
#include "base/memory/scoped_refptr.h"
#include "third_party/blink/renderer/core/core_export.h"
#include "third_party/blink/renderer/platform/wtf/text/wtf_string.h"

class SkPixmap;

namespace gfx {
class QuadF;
class RectF;
}  // namespace gfx

namespace blink {

class ExecutionContext;
class StaticBitmapImage;

// Orbverse fingerprinting protection ("farbling"), written from scratch for
// Orbverse (docs/SECURITY-SPEED-PLAN.md §7.3/§7.4). No Brave, Bromite,
// Cromite or Vanadium code.
//
// Readback APIs that fingerprinting scripts hash (canvas pixels, WebGL
// readPixels, Web Audio samples, text metrics, client rects) get tiny,
// deterministic changes derived from a per-session key and the TOP-LEVEL
// site (eTLD+1) of the calling context:
//   * the same site sees the same values for the whole browser session, so
//     pages that read a canvas twice get identical results;
//   * different sites, and the same site after a browser restart, see
//     different values, so the hash can't link visits across sites/sessions;
//   * private windows have their own key.
// Iframes and dedicated workers use the top-level page's site.
//
// Levels (profile pref orbverse.security.fingerprinting_level, per-site off
// switch through the "Protections for this site" setting):
//   kOff       nothing changes.
//   kStandard  (default) a few pixels change by one step in the lowest bit;
//              audio samples' lowest 2 mantissa bits; metrics/rects scaled
//              by < 0.0004 %.
//   kStrict    Chromium's canvas-interventions noise on every pixel (±3),
//              4 mantissa bits of audio, larger metric scaling, web-visible
//              system fonts limited to fonts every Windows 10/11 has.
//
// All functions are static, thread-safe and cheap when protection is off.
class CORE_EXPORT OrbverseFarbling {
 public:
  enum class Level : int32_t {
    kOff = 0,
    kStandard = 1,
    kStrict = 2,
  };

  // What applies to one context: the level, and the per-site seed (only
  // meaningful when level != kOff).
  struct Params {
    Level level = Level::kOff;
    uint64_t seed = 0;
  };

  // Process-wide configuration (from WebOrbverseFarbling::Configure). Until
  // the browser's configuration arrives the level is kStandard with a random
  // per-process key, so nothing leaks before configuration.
  static void Configure(uint64_t session_key_high,
                        uint64_t session_key_low,
                        Level level,
                        std::vector<std::string> sites_off);

  // Level and seed for code running in `context` (nullptr: off).
  static Params GetParams(const ExecutionContext* context);

  // Canvas 2D getImageData() result (8-bit RGBA/BGRA, tightly packed rows).
  static void FarblePixmap(const ExecutionContext* context,
                           const SkPixmap& pixmap);

  // 8-bit RGBA pixels of a `width` x `height` image, tightly packed
  // (WebGL readPixels with RGBA/UNSIGNED_BYTE).
  static void FarbleRgba8(const ExecutionContext* context,
                          base::span<uint8_t> pixels,
                          int width,
                          int height);

  // Canvas snapshot before toDataURL()/toBlob()/convertToBlob(): returns a
  // farbled copy, or `image` unchanged when protection is off or the format
  // isn't 8-bit.
  static scoped_refptr<StaticBitmapImage> FarbleImage(
      const ExecutionContext* context,
      scoped_refptr<StaticBitmapImage> image);

  // Web Audio samples (AudioBuffer channel data, AnalyserNode float data).
  // Idempotent: farbling already-farbled samples changes nothing, so a
  // buffer read many times doesn't drift.
  static void FarbleAudio(const ExecutionContext* context,
                          base::span<float> samples);

  // AnalyserNode getByteFrequencyData()/getByteTimeDomainData() (8-bit).
  // The lowest bit of every value except 0 and 255 becomes a keyed function
  // of the other 7 bits: idempotent, at most +-1 of 255, like FarbleAudio.
  static void FarbleAudioBytes(const ExecutionContext* context,
                               base::span<uint8_t> values);

  // WebGPU readback: bytes a page maps from a MAP_READ buffer that a
  // copyTextureToBuffer() from an 8-bit RGBA/BGRA texture wrote (rows may
  // be padded). A few opaque pixels get a keyed lowest bit in one colour
  // channel, chosen from the site seed and the content with lowest bits
  // ignored, so farbling twice gives the same bytes. Same for Standard and
  // Strict. Buffers filled by compute shaders or other copies are never
  // touched.
  static void FarbleGpuReadback(const ExecutionContext* context,
                                base::span<uint8_t> bytes);

  // navigator.mediaDevices.enumerateDevices(): reorders `order` (indices
  // into one device kind's list) with a per-site keyed shuffle, keeping the
  // first `keep_first` entries (the system default devices) in place. No
  // change when protection is off. `kind` separates the device kinds.
  static void ShuffleDeviceOrder(const ExecutionContext* context,
                                 uint32_t kind,
                                 size_t keep_first,
                                 base::span<uint32_t> order);

  // Factor for canvas measureText() results (1.0 when off).
  static double TextMetricsFactor(const ExecutionContext* context);

  // getClientRects()/getBoundingClientRect() results.
  static void FarbleRect(const ExecutionContext* context, gfx::RectF& rect);
  static void FarbleQuad(const ExecutionContext* context, gfx::QuadF& quad);

  // Strict level only: whether a page in `context` may use the locally
  // installed font `family` (CSS font-family and @font-face local()). Fonts
  // that ship with every Windows 10/11 install, including every script font
  // (Indic, CJK, Arabic, Hebrew, Thai, Ethiopic...), are always allowed.
  static bool IsLocalFontAllowed(const ExecutionContext* context,
                                 const String& family);

  // Exposed for tests.
  static uint64_t SipHash24ForTesting(uint64_t key0,
                                      uint64_t key1,
                                      base::span<const uint8_t> data);

  OrbverseFarbling() = delete;
};

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_RENDERER_CORE_ORBVERSE_ORBVERSE_FARBLING_H_
