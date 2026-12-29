// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_SAVE_H_
#define CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_SAVE_H_

#include <cstdint>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback_forward.h"
#include "base/time/time.h"
#include "third_party/skia/include/core/SkBitmap.h"

class GURL;

namespace content {
class BrowserContext;
}

namespace orbverse::screenshot {

// "Screenshot 2026-12-29 14.05.22 tidelines.example.png" (local time; no
// host for IP addresses, files and other pages without one).
base::FilePath::StringType GetScreenshotFileName(const GURL& page_url,
                                                 base::Time when);

// Writes the image to the profile's download folder, as a new file (" (1)"
// etc. on name clashes), on the thread pool. `done` gets the full path, or an
// empty path on failure. Pass either `png` (full page: already compressed) or
// `bitmap` (selection and visible area: encoded here, off the UI thread).
// Nothing is written anywhere else, and nothing is uploaded.
void SaveToDownloads(content::BrowserContext* context,
                     std::vector<uint8_t> png,
                     SkBitmap bitmap,
                     base::FilePath::StringType file_name,
                     base::OnceCallback<void(base::FilePath)> done);

// Decodes a PNG on the thread pool (for Copy and the thumbnail). `done` gets
// a null bitmap on failure.
void DecodePng(std::vector<uint8_t> png,
               base::OnceCallback<void(SkBitmap)> done);

// Scales `source` to `width` DIP-free pixels wide, keeping the top
// `max_height` pixels of the result (the card's top-aligned thumbnail), on
// the thread pool.
void MakeThumbnail(SkBitmap source,
                   int width,
                   int max_height,
                   base::OnceCallback<void(SkBitmap)> done);

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_ORBVERSE_SCREENSHOT_SCREENSHOT_SAVE_H_
