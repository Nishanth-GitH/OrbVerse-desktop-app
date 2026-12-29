// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "third_party/blink/renderer/core/orbverse/orbverse_farbling.h"

#include <algorithm>
#include <array>
#include <bit>
#include <set>
#include <string_view>
#include <utility>

#include "base/compiler_specific.h"
#include "base/containers/span.h"
#include "base/no_destructor.h"
#include "base/numerics/byte_conversions.h"
#include "base/rand_util.h"
#include "base/strings/string_util.h"
#include "base/synchronization/lock.h"
#include "base/thread_annotations.h"
#include "third_party/blink/public/common/fingerprinting_protection/noise_token.h"
#include "third_party/blink/renderer/core/canvas_interventions/noise_hash.h"
#include "third_party/blink/renderer/core/canvas_interventions/noise_helper.h"
#include "third_party/blink/renderer/core/execution_context/execution_context.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/workers/worker_global_scope.h"
#include "third_party/blink/renderer/platform/graphics/static_bitmap_image.h"
#include "third_party/blink/renderer/platform/graphics/unaccelerated_static_bitmap_image.h"
#include "third_party/blink/renderer/platform/network/blink_schemeful_site.h"
#include "third_party/blink/renderer/platform/storage/blink_storage_key.h"
#include "third_party/blink/renderer/platform/weborigin/kurl.h"
#include "third_party/blink/renderer/platform/weborigin/security_origin.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "third_party/skia/include/core/SkImage.h"
#include "third_party/skia/include/core/SkImageInfo.h"
#include "third_party/skia/include/core/SkPixmap.h"
#include "ui/gfx/geometry/quad_f.h"
#include "ui/gfx/geometry/rect_f.h"

namespace blink {

namespace {

// Domain-separation tags for the values derived from a site seed.
constexpr uint64_t kTagPixels = 0x6f72622d70697865;  // "orb-pixe"
constexpr uint64_t kTagAudio = 0x6f72622d61756469;   // "orb-audi"
constexpr uint64_t kTagText = 0x6f72622d74657874;    // "orb-text"
constexpr uint64_t kTagRectX = 0x6f72622d72656378;   // "orb-recx"
constexpr uint64_t kTagRectY = 0x6f72622d72656379;   // "orb-recy"
constexpr uint64_t kTagAudioBytes = 0x6f72622d61756462;  // "orb-audb"
constexpr uint64_t kTagGpu = 0x6f72622d67707572;         // "orb-gpur"
constexpr uint64_t kTagDevices = 0x6f72622d64657673;     // "orb-devs"

// ---------------------------------------------------------------------------
// SipHash-2-4 (Aumasson & Bernstein, public-domain reference algorithm),
// written from the specification: a keyed PRF, so a site can't compute the
// seed of another site without the session key.

inline uint64_t RotL(uint64_t x, int b) {
  return (x << b) | (x >> (64 - b));
}

inline void SipRound(uint64_t& v0, uint64_t& v1, uint64_t& v2, uint64_t& v3) {
  v0 += v1;
  v1 = RotL(v1, 13);
  v1 ^= v0;
  v0 = RotL(v0, 32);
  v2 += v3;
  v3 = RotL(v3, 16);
  v3 ^= v2;
  v0 += v3;
  v3 = RotL(v3, 21);
  v3 ^= v0;
  v2 += v1;
  v1 = RotL(v1, 17);
  v1 ^= v2;
  v2 = RotL(v2, 32);
}

uint64_t SipHash24(uint64_t k0, uint64_t k1, base::span<const uint8_t> data) {
  uint64_t v0 = k0 ^ 0x736f6d6570736575ULL;
  uint64_t v1 = k1 ^ 0x646f72616e646f6dULL;
  uint64_t v2 = k0 ^ 0x6c7967656e657261ULL;
  uint64_t v3 = k1 ^ 0x7465646279746573ULL;
  const uint64_t length = data.size();
  while (data.size() >= 8u) {
    const uint64_t m = base::U64FromLittleEndian(data.first<8u>());
    v3 ^= m;
    SipRound(v0, v1, v2, v3);
    SipRound(v0, v1, v2, v3);
    v0 ^= m;
    data = data.subspan(8u);
  }
  uint64_t b = length << 56;
  for (size_t i = 0; i < data.size(); ++i) {
    b |= static_cast<uint64_t>(data[i]) << (8 * i);
  }
  v3 ^= b;
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  v0 ^= b;
  v2 ^= 0xff;
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  return v0 ^ v1 ^ v2 ^ v3;
}

// SplitMix64 finaliser: a fast, well-distributed 64-bit mixer.
inline uint64_t Mix(uint64_t z) {
  z += 0x9e3779b97f4a7c15ULL;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

// Cheap 64-bit content hash (FNV-style over 8-byte words), so the pixel
// noise depends on what was drawn: re-reading the same canvas gives the same
// result, different drawings get different noise.
uint64_t ContentHash(base::span<const uint8_t> data) {
  uint64_t h = 0xcbf29ce484222325ULL;
  while (data.size() >= 8u) {
    h ^= base::U64FromLittleEndian(data.first<8u>());
    h *= 0x100000001b3ULL;
    h ^= h >> 29;
    data = data.subspan(8u);
  }
  for (uint8_t byte : data) {
    h ^= byte;
    h *= 0x100000001b3ULL;
  }
  return h;
}

// ContentHash() with the lowest bit of every byte ignored, so farbling that
// only sets lowest bits doesn't change which pixels get farbled.
uint64_t ContentHashHighBits(base::span<const uint8_t> data) {
  constexpr uint64_t kHighBits = 0xfefefefefefefefeULL;
  uint64_t h = 0xcbf29ce484222325ULL;
  while (data.size() >= 8u) {
    h ^= base::U64FromLittleEndian(data.first<8u>()) & kHighBits;
    h *= 0x100000001b3ULL;
    h ^= h >> 29;
    data = data.subspan(8u);
  }
  for (uint8_t byte : data) {
    h ^= byte & 0xfeu;
    h *= 0x100000001b3ULL;
  }
  return h;
}

// A value in [-1, 1] derived from `seed` and `tag`, never exactly 0.
double SignedUnit(uint64_t seed, uint64_t tag) {
  const uint64_t r = Mix(seed ^ tag);
  // 53 random bits -> [0, 1), then to [-1, 1).
  double unit = static_cast<double>(r >> 11) / static_cast<double>(1ULL << 53);
  double value = unit * 2.0 - 1.0;
  if (value > -0.05 && value < 0.05) {
    value = value < 0 ? -0.05 : 0.05;
  }
  return value;
}

// ---------------------------------------------------------------------------
// Process-wide configuration.

struct State {
  State()
      : key_high(base::RandUint64()),
        key_low(base::RandUint64()),
        opaque_nonce(base::RandUint64()) {}

  base::Lock lock;
  uint64_t key_high GUARDED_BY(lock);
  uint64_t key_low GUARDED_BY(lock);
  OrbverseFarbling::Level level GUARDED_BY(lock) =
      OrbverseFarbling::Level::kStandard;
  std::set<std::string, std::less<>> sites_off GUARDED_BY(lock);
  // Seed for top-level documents with an opaque origin (sandboxed pages).
  const uint64_t opaque_nonce;
};

State& GetState() {
  static base::NoDestructor<State> state;
  return *state;
}

// The top-level site of `context` as "host" (registrable domain), "" for an
// opaque top-level origin, or nullopt when the context is not a web page
// (chrome://, extensions, file:...) and must not be farbled.
std::optional<std::string> TopLevelSiteHost(const ExecutionContext* context) {
  if (!context) {
    return std::nullopt;
  }
  String serialized;
  if (context->IsWindow()) {
    serialized = static_cast<const LocalDOMWindow*>(context)
                     ->GetStorageKey()
                     .GetTopLevelSite()
                     .Serialize();
  } else {
    const SecurityOrigin* origin = nullptr;
    if (context->IsWorkerGlobalScope()) {
      origin = static_cast<const WorkerGlobalScope*>(context)
                   ->top_level_frame_security_origin();
    }
    if (!origin) {
      origin = context->GetSecurityOrigin();
    }
    if (!origin) {
      return std::nullopt;
    }
    serialized =
        BlinkSchemefulSite(scoped_refptr<const SecurityOrigin>(origin))
            .Serialize();
  }
  if (serialized == "null") {
    return std::string();
  }
  const KURL url(serialized);
  if (!url.IsValid() || !url.ProtocolIsInHttpFamily()) {
    return std::nullopt;
  }
  return url.Host().ToString().Utf8();
}

// ---------------------------------------------------------------------------
// Pixels.

// Standard: flip the lowest bit of one colour channel of a few opaque
// pixels, chosen from the site seed and the image content. Invisible, and
// enough to change any hash of the image.
void FarbleRgba8Standard(uint64_t seed, base::span<uint8_t> pixels) {
  const size_t pixel_count = pixels.size() / 4u;
  if (pixel_count < 16u) {
    return;
  }
  uint64_t state = Mix(seed ^ kTagPixels ^ ContentHash(pixels));
  const size_t changes = std::clamp<size_t>(pixel_count / 4096u, 4u, 32u);
  for (size_t i = 0; i < changes; ++i) {
    state = Mix(state);
    const size_t index = static_cast<size_t>(state % pixel_count);
    const size_t channel = static_cast<size_t>((state >> 40) % 3u);
    base::span<uint8_t> pixel = pixels.subspan(index * 4u, 4u);
    // Only opaque pixels: alpha is byte 3 in both RGBA and BGRA, and a
    // changed colour can't break premultiplied alpha when alpha is 255.
    if (pixel[3] != 255u) {
      continue;
    }
    pixel[channel] ^= 1u;
  }
}

void FarbleRgba8WithParams(const OrbverseFarbling::Params& params,
                           base::span<uint8_t> pixels,
                           int width,
                           int height) {
  if (params.level == OrbverseFarbling::Level::kOff || width <= 0 ||
      height <= 0 ||
      pixels.size() != static_cast<size_t>(width) *
                           static_cast<size_t>(height) * 4u) {
    return;
  }
  if (params.level == OrbverseFarbling::Level::kStrict) {
    // Chromium's own canvas-interventions noise (every pixel, +-3), seeded
    // with the Orbverse site seed instead of Chromium's (unset) token.
    NoisePixels(NoiseHash(NoiseToken(params.seed ^ kTagPixels)), pixels,
                width, height);
    return;
  }
  FarbleRgba8Standard(params.seed, pixels);
}

bool Is8BitRgba(SkColorType type) {
  return type == kRGBA_8888_SkColorType || type == kBGRA_8888_SkColorType;
}

// ---------------------------------------------------------------------------
// Fonts that every Windows 10/11 installation has, or that Windows installs
// automatically with a display language (the "supplemental fonts"), in lower
// case. Strict mode lets pages see only these system fonts, so the list of
// installed fonts stops being a fingerprint, while every script still
// renders: Indic (Nirmala UI and the older per-script fonts), CJK, Arabic,
// Hebrew, Thai, Khmer, Lao, Ethiopic, Cherokee, Mongolian, Tibetan, Yi...
constexpr auto kWindowsFonts = std::to_array<std::string_view>({
    // Latin, Greek, Cyrillic and symbols (Windows 10/11 default set).
    "arial", "arial black", "arial nova", "bahnschrift", "calibri",
    "calibri light", "cambria", "cambria math", "candara", "candara light",
    "cascadia code", "cascadia mono", "comic sans ms", "consolas",
    "constantia", "corbel", "corbel light", "courier new", "franklin gothic",
    "franklin gothic medium", "gabriola", "georgia", "georgia pro",
    "holomdl2 assets", "hololens mdl2 assets", "impact", "ink free",
    "lucida console", "lucida sans unicode", "marlett", "microsoft sans serif",
    "mv boli", "palatino linotype", "segoe fluent icons", "segoe mdl2 assets",
    "segoe print", "segoe script", "segoe ui", "segoe ui black",
    "segoe ui emoji", "segoe ui historic", "segoe ui light",
    "segoe ui semibold", "segoe ui semilight", "segoe ui symbol",
    "segoe ui variable", "segoe ui variable display",
    "segoe ui variable small", "segoe ui variable text", "sitka",
    "sitka banner", "sitka display", "sitka heading", "sitka small",
    "sitka subheading", "sitka text", "sylfaen", "symbol", "tahoma",
    "times new roman", "trebuchet ms", "verdana", "webdings", "wingdings",
    // Indic (Nirmala UI covers all Indian scripts; per-script fonts come
    // with the Indic supplemental fonts).
    "nirmala ui", "nirmala ui semilight", "nirmala text", "aparajita",
    "gautami", "iskoola pota", "kalinga", "kartika", "kokila", "latha",
    "mangal", "raavi", "shonar bangla", "shruti", "tunga", "utsaah", "vani",
    "vijaya", "vrinda",
    // Southeast Asian.
    "daunpenh", "dokchampa", "khmer ui", "lao ui", "leelawadee",
    "leelawadee ui", "leelawadee ui semilight", "moolboran", "myanmar text",
    "javanese text", "angsana new", "angsanaupc", "browallia new",
    "browalliaupc", "cordia new", "cordiaupc", "dilleniaupc", "eucrosiaupc",
    "freesiaupc", "irisupc", "jasmineupc", "kodchiangupc", "lilyupc",
    // CJK.
    "microsoft yahei", "microsoft yahei ui", "microsoft yahei light",
    "simsun", "nsimsun", "simsun-extb", "simsun-extg", "simhei", "kaiti",
    "fangsong", "dengxian", "dengxian light", "microsoft jhenghei",
    "microsoft jhenghei ui", "microsoft jhenghei light", "mingliu",
    "pmingliu", "mingliu-extb", "pmingliu-extb", "mingliu_hkscs",
    "mingliu_hkscs-extb", "dfkai-sb", "malgun gothic",
    "malgun gothic semilight", "batang", "batangche", "gulim", "gulimche",
    "dotum", "dotumche", "gungsuh", "gungsuhche", "yu gothic",
    "yu gothic ui", "yu gothic light", "yu gothic medium", "yu mincho",
    "meiryo", "meiryo ui", "ms gothic", "ms pgothic", "ms ui gothic",
    "ms mincho", "ms pmincho", "biz udgothic", "biz udpgothic",
    "biz udmincho", "biz udpmincho", "ud digi kyokasho",
    "ud digi kyokasho n-r", "ud digi kyokasho nk-r",
    // Arabic, Hebrew, Syriac, Thaana.
    "aldhabi", "andalus", "arabic typesetting", "microsoft uighur",
    "sakkal majalla", "simplified arabic", "simplified arabic fixed",
    "traditional arabic", "urdu typesetting", "aharoni", "david",
    "frankruehl", "gisha", "levenim mt", "miriam", "miriam fixed",
    "narkisim", "rod", "estrangelo edessa",
    // African, American and other scripts.
    "ebrima", "gadugi", "nyala", "plantagenet cherokee", "euphemia",
    "mongolian baiti", "microsoft himalaya", "microsoft new tai lue",
    "microsoft phagspa", "microsoft tai le", "microsoft yi baiti",
});

std::string NormaliseFontName(const String& name) {
  std::string lower = base::ToLowerASCII(name.StripWhiteSpace().Utf8());
  if (lower.size() >= 2 && (lower.front() == '"' || lower.front() == '\'') &&
      lower.back() == lower.front()) {
    lower = lower.substr(1, lower.size() - 2);
  }
  return lower;
}

std::string WithoutSpaces(std::string_view name) {
  std::string out;
  out.reserve(name.size());
  for (char c : name) {
    if (c != ' ') {
      out.push_back(c);
    }
  }
  return out;
}

bool IsWindowsFont(const std::string& name) {
  static const base::NoDestructor<std::set<std::string_view, std::less<>>>
      kSet(kWindowsFonts.begin(), kWindowsFonts.end());
  if (kSet->contains(name)) {
    return true;
  }
  // local() takes full and PostScript names: "Arial Bold", "Arial-BoldMT",
  // "SegoeUI-Semibold". Accept them when they start with an allowed family.
  const std::string compact = WithoutSpaces(name);
  for (std::string_view family : kWindowsFonts) {
    if (name.size() > family.size() && name.starts_with(family) &&
        name[family.size()] == ' ') {
      return true;
    }
    const std::string compact_family = WithoutSpaces(family);
    if (compact.size() > compact_family.size() &&
        compact.starts_with(compact_family) &&
        (compact[compact_family.size()] == '-' ||
         compact.compare(compact_family.size(), 2, "mt") == 0)) {
      return true;
    }
  }
  return false;
}

}  // namespace

// static
void OrbverseFarbling::Configure(uint64_t session_key_high,
                                 uint64_t session_key_low,
                                 Level level,
                                 std::vector<std::string> sites_off) {
  State& state = GetState();
  base::AutoLock lock(state.lock);
  state.key_high = session_key_high;
  state.key_low = session_key_low;
  state.level = level;
  state.sites_off =
      std::set<std::string, std::less<>>(std::make_move_iterator(sites_off.begin()),
                                         std::make_move_iterator(sites_off.end()));
}

// static
OrbverseFarbling::Params OrbverseFarbling::GetParams(
    const ExecutionContext* context) {
  Params params;
  const std::optional<std::string> host = TopLevelSiteHost(context);
  if (!host) {
    return params;
  }
  State& state = GetState();
  uint64_t key_high;
  uint64_t key_low;
  {
    base::AutoLock lock(state.lock);
    if (state.level == Level::kOff ||
        (!host->empty() && state.sites_off.contains(*host))) {
      return params;
    }
    params.level = state.level;
    key_high = state.key_high;
    key_low = state.key_low;
  }
  if (host->empty()) {
    params.seed = Mix(state.opaque_nonce ^ key_high ^ Mix(key_low));
    return params;
  }
  const std::string message = "orbverse-site:" + *host;
  params.seed =
      SipHash24(key_high, key_low, base::as_byte_span(message));
  return params;
}

// static
void OrbverseFarbling::FarblePixmap(const ExecutionContext* context,
                                    const SkPixmap& pixmap) {
  if (!pixmap.addr() || !Is8BitRgba(pixmap.colorType()) ||
      pixmap.rowBytes() != static_cast<size_t>(pixmap.width()) * 4u) {
    return;
  }
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return;
  }
  // SAFETY: `pixmap` describes width x height pixels of 4 bytes with rows of
  // exactly width * 4 bytes (checked above), i.e. computeByteSize() bytes.
  base::span<uint8_t> pixels = UNSAFE_BUFFERS(
      base::span(static_cast<uint8_t*>(pixmap.writable_addr()),
                 pixmap.computeByteSize()));
  FarbleRgba8WithParams(params, pixels, pixmap.width(), pixmap.height());
}

// static
void OrbverseFarbling::FarbleRgba8(const ExecutionContext* context,
                                   base::span<uint8_t> pixels,
                                   int width,
                                   int height) {
  const Params params = GetParams(context);
  FarbleRgba8WithParams(params, pixels, width, height);
}

// static
scoped_refptr<StaticBitmapImage> OrbverseFarbling::FarbleImage(
    const ExecutionContext* context,
    scoped_refptr<StaticBitmapImage> image) {
  if (!image) {
    return image;
  }
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return image;
  }
  PaintImage paint_image = image->PaintImageForCurrentFrame();
  const SkImageInfo source_info = paint_image.GetSkImageInfo();
  if (!Is8BitRgba(source_info.colorType()) || image->width() <= 0 ||
      image->height() <= 0) {
    return image;
  }
  // Unpremultiplied copy: the noise works on the values pages read back.
  const SkImageInfo info =
      SkImageInfo::Make(image->width(), image->height(), kRGBA_8888_SkColorType,
                        kUnpremul_SkAlphaType, source_info.refColorSpace());
  SkBitmap bitmap;
  if (!bitmap.tryAllocPixels(info, info.minRowBytes())) {
    return image;
  }
  if (!paint_image.readPixels(info, bitmap.getPixels(), bitmap.rowBytes(), 0,
                              0)) {
    return image;
  }
  // SAFETY: tryAllocPixels() allocated computeByteSize() bytes with tight
  // rows (minRowBytes()).
  base::span<uint8_t> pixels = UNSAFE_BUFFERS(base::span(
      static_cast<uint8_t*>(bitmap.getPixels()), bitmap.computeByteSize()));
  FarbleRgba8WithParams(params, pixels, image->width(), image->height());
  bitmap.setImmutable();
  return UnacceleratedStaticBitmapImage::Create(
      SkImages::RasterFromBitmap(bitmap), image->Orientation());
}

// static
void OrbverseFarbling::FarbleAudio(const ExecutionContext* context,
                                   base::span<float> samples) {
  if (samples.empty()) {
    return;
  }
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return;
  }
  // Replace the lowest mantissa bits with bits derived from the seed and the
  // remaining (high) bits: about 2^-22 (Standard) or 2^-20 (Strict) relative
  // change, inaudible. The result only depends on the high bits, so it's
  // idempotent and independent of where in the buffer a sample is.
  const uint32_t mask = params.level == Level::kStrict ? 0xfu : 0x3u;
  const uint64_t key = Mix(params.seed ^ kTagAudio);
  for (float& sample : samples) {
    const uint32_t bits = std::bit_cast<uint32_t>(sample);
    const uint32_t exponent = (bits >> 23) & 0xffu;
    if (exponent == 0u || exponent == 0xffu) {
      continue;  // Zero, denormal, infinity, NaN: unchanged.
    }
    const uint32_t high = bits & ~mask;
    const uint32_t noise = static_cast<uint32_t>(Mix(key ^ high)) & mask;
    sample = std::bit_cast<float>(high | noise);
  }
}

// static
void OrbverseFarbling::FarbleAudioBytes(const ExecutionContext* context,
                                        base::span<uint8_t> values) {
  if (values.empty()) {
    return;
  }
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return;
  }
  const uint64_t key = Mix(params.seed ^ kTagAudioBytes);
  for (uint8_t& value : values) {
    if (value == 0u || value == 255u) {
      continue;  // Silence and full scale stay exact.
    }
    const uint8_t high = value & 0xfeu;
    value = high | static_cast<uint8_t>(Mix(key ^ high) & 1u);
  }
}

// static
void OrbverseFarbling::FarbleGpuReadback(const ExecutionContext* context,
                                         base::span<uint8_t> bytes) {
  const size_t pixel_count = bytes.size() / 4u;
  if (pixel_count < 16u) {
    return;
  }
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return;
  }
  uint64_t state =
      Mix(params.seed ^ kTagGpu ^ ContentHashHighBits(bytes));
  const size_t changes = std::clamp<size_t>(pixel_count / 2048u, 8u, 64u);
  for (size_t i = 0; i < changes; ++i) {
    state = Mix(state);
    const size_t index = static_cast<size_t>(state % pixel_count);
    const size_t channel = static_cast<size_t>((state >> 40) % 3u);
    base::span<uint8_t> pixel = bytes.subspan(index * 4u, 4u);
    // Opaque pixels only (alpha is byte 3 in RGBA and BGRA; padding bytes
    // between rows are normally 0 and skipped too).
    if (pixel[3] != 255u) {
      continue;
    }
    // Set (not flip) the lowest bit: idempotent.
    pixel[channel] = static_cast<uint8_t>((pixel[channel] & 0xfeu) |
                                          ((state >> 21) & 1u));
  }
}

// static
void OrbverseFarbling::ShuffleDeviceOrder(const ExecutionContext* context,
                                          uint32_t kind,
                                          size_t keep_first,
                                          base::span<uint32_t> order) {
  if (order.size() <= keep_first + 1u) {
    return;
  }
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return;
  }
  base::span<uint32_t> rest = order.subspan(keep_first);
  uint64_t state = Mix(params.seed ^ kTagDevices ^ (uint64_t{kind} << 32) ^
                       rest.size());
  // Fisher-Yates with the keyed generator: the same site gets the same order
  // for the same device list during a session.
  for (size_t i = rest.size() - 1u; i > 0u; --i) {
    state = Mix(state);
    const size_t j = static_cast<size_t>(state % (i + 1u));
    std::swap(rest[i], rest[j]);
  }
}

// static
double OrbverseFarbling::TextMetricsFactor(const ExecutionContext* context) {
  const Params params = GetParams(context);
  if (params.level == Level::kOff) {
    return 1.0;
  }
  const double scale = params.level == Level::kStrict ? 3e-5 : 3e-6;
  return 1.0 + SignedUnit(params.seed, kTagText) * scale;
}

namespace {

bool RectFactors(const ExecutionContext* context, float* x, float* y) {
  const OrbverseFarbling::Params params = OrbverseFarbling::GetParams(context);
  if (params.level == OrbverseFarbling::Level::kOff) {
    return false;
  }
  const double scale =
      params.level == OrbverseFarbling::Level::kStrict ? 1e-5 : 3e-6;
  *x = static_cast<float>(1.0 + SignedUnit(params.seed, kTagRectX) * scale);
  *y = static_cast<float>(1.0 + SignedUnit(params.seed, kTagRectY) * scale);
  return true;
}

}  // namespace

// static
void OrbverseFarbling::FarbleRect(const ExecutionContext* context,
                                  gfx::RectF& rect) {
  float x = 1.0f;
  float y = 1.0f;
  if (!rect.IsEmpty() && RectFactors(context, &x, &y)) {
    rect.Scale(x, y);
  }
}

// static
void OrbverseFarbling::FarbleQuad(const ExecutionContext* context,
                                  gfx::QuadF& quad) {
  float x = 1.0f;
  float y = 1.0f;
  if (RectFactors(context, &x, &y)) {
    quad.Scale(x, y);
  }
}

// static
bool OrbverseFarbling::IsLocalFontAllowed(const ExecutionContext* context,
                                          const String& family) {
  if (family.empty()) {
    return true;
  }
  if (GetParams(context).level != Level::kStrict) {
    return true;
  }
  return IsWindowsFont(NormaliseFontName(family));
}

// static
uint64_t OrbverseFarbling::SipHash24ForTesting(uint64_t key0,
                                               uint64_t key1,
                                               base::span<const uint8_t> data) {
  return SipHash24(key0, key1, data);
}

}  // namespace blink
