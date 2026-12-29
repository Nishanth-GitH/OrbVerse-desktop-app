// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_ORBVERSE_SCREENSHOT_FULL_PAGE_CAPTURE_H_
#define CHROME_BROWSER_ORBVERSE_SCREENSHOT_FULL_PAGE_CAPTURE_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "base/containers/span.h"
#include "base/functional/callback.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/values.h"
#include "content/public/browser/devtools_agent_host_client.h"
#include "ui/gfx/geometry/size.h"

namespace content {
class DevToolsAgentHost;
class WebContents;
}  // namespace content

namespace orbverse::screenshot {

// Captures the whole page of a tab, beyond the viewport, through an
// in-browser DevTools client (docs/FEATURES-EXTRAS-PLAN.md section 4.2):
// Page.getLayoutMetrics for the content size, then Page.captureScreenshot
// with captureBeyondViewport. The client is trusted, in-process, attached to
// this tab only and detached as soon as the image arrives (or on failure).
// It shows no "is being debugged" bar (that bar belongs to the extension
// debugger API) and works next to an open DevTools window (multi-client).
//
// Limits (shown in the result card, not hidden): pages taller than
// kMaxDevicePixels device pixels are cut there (the GPU's maximum texture
// size); `100vh` elements stretch, fixed headers appear once at the top,
// lazy images below the fold may be blank, and DRM video is black.
class FullPageCapture : public content::DevToolsAgentHostClient {
 public:
  static constexpr int kMaxDevicePixels = 16384;

  struct Result {
    Result();
    Result(Result&&);
    Result& operator=(Result&&);
    ~Result();

    // PNG bytes as produced by the compositor. Kept compressed; decoded only
    // for the thumbnail and for Copy.
    std::vector<uint8_t> png;
    // Image size in device pixels.
    gfx::Size size;
    // True if the page was taller (or wider) than kMaxDevicePixels.
    bool cut = false;
  };
  // Runs once, with std::nullopt on failure (DevTools refused by policy,
  // page closed, protocol error).
  using Callback = base::OnceCallback<void(std::optional<Result>)>;

  FullPageCapture(content::WebContents* web_contents, Callback callback);
  FullPageCapture(const FullPageCapture&) = delete;
  FullPageCapture& operator=(const FullPageCapture&) = delete;
  // Detaches if still attached; the callback is not run.
  ~FullPageCapture() override;

  // Attaches and sends the first command. The callback may run before this
  // returns (attach refused).
  void Start();

  // content::DevToolsAgentHostClient:
  void DispatchProtocolMessage(content::DevToolsAgentHost* agent_host,
                               base::span<const uint8_t> message) override;
  void AgentHostClosed(content::DevToolsAgentHost* agent_host) override;
  bool IsTrusted() override;
  bool MayReadLocalFiles() override;
  bool MayWriteLocalFiles() override;
  std::string GetTypeForMetrics() override;

 private:
  void SendCommand(int id, const std::string& method, base::DictValue params);
  void OnLayoutMetrics(const base::DictValue& result);
  void OnScreenshotParsed(std::optional<std::vector<uint8_t>> png);
  void Detach();
  void Finish(std::optional<Result> result);

  base::WeakPtr<content::WebContents> web_contents_;
  scoped_refptr<content::DevToolsAgentHost> agent_host_;
  Callback callback_;
  gfx::Size expected_size_;
  bool cut_ = false;
  bool waiting_for_screenshot_ = false;

  base::WeakPtrFactory<FullPageCapture> weak_factory_{this};
};

}  // namespace orbverse::screenshot

#endif  // CHROME_BROWSER_ORBVERSE_SCREENSHOT_FULL_PAGE_CAPTURE_H_
