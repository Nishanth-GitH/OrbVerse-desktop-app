// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/screenshot/screenshot_save.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/strings/stringprintf.h"
#include "base/task/thread_pool.h"
#include "chrome/browser/download/download_prefs.h"
#include "skia/ext/image_operations.h"
#include "third_party/skia/include/core/SkRect.h"
#include "ui/gfx/codec/png_codec.h"
#include "url/gurl.h"

namespace orbverse::screenshot {

namespace {

base::FilePath WriteOnPool(base::FilePath dir,
                           base::FilePath::StringType file_name,
                           std::vector<uint8_t> png,
                           SkBitmap bitmap) {
  if (png.empty() && !bitmap.isNull()) {
    std::optional<std::vector<uint8_t>> encoded =
        gfx::PNGCodec::EncodeBGRASkBitmap(bitmap,
                                          /*discard_transparency=*/true);
    if (!encoded) {
      return base::FilePath();
    }
    png = std::move(*encoded);
  }
  if (png.empty() || dir.empty()) {
    return base::FilePath();
  }
  if (!base::DirectoryExists(dir) && !base::CreateDirectory(dir)) {
    return base::FilePath();
  }
  const base::FilePath path = base::GetUniquePath(dir.Append(file_name));
  if (path.empty() || !base::WriteFile(path, png)) {
    return base::FilePath();
  }
  return path;
}

SkBitmap DecodeOnPool(std::vector<uint8_t> png) {
  return gfx::PNGCodec::Decode(png);
}

SkBitmap ThumbnailOnPool(SkBitmap source, int width, int max_height) {
  if (source.isNull() || source.width() <= 0 || width <= 0) {
    return SkBitmap();
  }
  const double scale = static_cast<double>(width) / source.width();
  // Keep only the top rows that end up in the card (top-aligned cover).
  const int source_rows =
      std::clamp(static_cast<int>(std::ceil(max_height / scale)), 1,
                 source.height());
  SkBitmap top;
  if (!source.extractSubset(&top,
                            SkIRect::MakeWH(source.width(), source_rows))) {
    return SkBitmap();
  }
  const int height =
      std::max(1, static_cast<int>(source_rows * scale + 0.5));
  return skia::ImageOperations::Resize(
      top, skia::ImageOperations::RESIZE_GOOD, width, height);
}

}  // namespace

base::FilePath::StringType GetScreenshotFileName(const GURL& page_url,
                                                 base::Time when) {
  base::Time::Exploded t;
  when.LocalExplode(&t);
  std::string name =
      base::StringPrintf("Screenshot %04d-%02d-%02d %02d.%02d.%02d", t.year,
                         t.month, t.day_of_month, t.hour, t.minute, t.second);
  if (page_url.SchemeIsHTTPOrHTTPS() && page_url.has_host() &&
      !page_url.HostIsIPAddress()) {
    std::string host(page_url.host());
    // Hosts are letters, digits, '-' and '.', but keep the name safe anyway.
    std::replace_if(
        host.begin(), host.end(),
        [](char c) {
          return !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '.');
        },
        '_');
    name += " " + host;
  }
  name += ".png";
  return base::FilePath::FromUTF8Unsafe(name).value();
}

void SaveToDownloads(content::BrowserContext* context,
                     std::vector<uint8_t> png,
                     SkBitmap bitmap,
                     base::FilePath::StringType file_name,
                     base::OnceCallback<void(base::FilePath)> done) {
  DownloadPrefs* prefs =
      context ? DownloadPrefs::FromBrowserContext(context) : nullptr;
  base::FilePath dir = prefs ? prefs->DownloadPath() : base::FilePath();
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_VISIBLE,
       base::TaskShutdownBehavior::BLOCK_SHUTDOWN},
      base::BindOnce(&WriteOnPool, std::move(dir), std::move(file_name),
                     std::move(png), std::move(bitmap)),
      std::move(done));
}

void DecodePng(std::vector<uint8_t> png,
               base::OnceCallback<void(SkBitmap)> done) {
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::TaskPriority::USER_BLOCKING},
      base::BindOnce(&DecodeOnPool, std::move(png)), std::move(done));
}

void MakeThumbnail(SkBitmap source,
                   int width,
                   int max_height,
                   base::OnceCallback<void(SkBitmap)> done) {
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::TaskPriority::USER_BLOCKING},
      base::BindOnce(&ThumbnailOnPool, std::move(source), width, max_height),
      std::move(done));
}

}  // namespace orbverse::screenshot
