// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/screenshot/full_page_capture.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "base/base64.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/task/thread_pool.h"
#include "content/public/browser/devtools_agent_host.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/web_contents.h"

namespace orbverse::screenshot {

namespace {

constexpr int kLayoutMetricsId = 1;
constexpr int kScreenshotId = 2;

// Runs on the thread pool: the reply holds the whole image as base64 (up to
// tens of MB), so neither the JSON parse nor the decode runs on the UI thread.
std::optional<std::vector<uint8_t>> ParseScreenshotReply(std::string json) {
  std::optional<base::DictValue> reply =
      base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC);
  if (!reply) {
    return std::nullopt;
  }
  const std::string* data = reply->FindStringByDottedPath("result.data");
  if (!data || data->empty()) {
    return std::nullopt;
  }
  return base::Base64Decode(*data);
}

}  // namespace

FullPageCapture::Result::Result() = default;
FullPageCapture::Result::Result(Result&&) = default;
FullPageCapture::Result& FullPageCapture::Result::operator=(Result&&) =
    default;
FullPageCapture::Result::~Result() = default;

FullPageCapture::FullPageCapture(content::WebContents* web_contents,
                                 Callback callback)
    : web_contents_(web_contents->GetWeakPtr()),
      callback_(std::move(callback)) {}

FullPageCapture::~FullPageCapture() {
  Detach();
}

void FullPageCapture::Start() {
  if (!web_contents_) {
    Finish(std::nullopt);
    return;
  }
  // The frame target (not the tab target), so Page.* commands go straight to
  // the page without Target.attachToTarget.
  agent_host_ = content::DevToolsAgentHost::GetOrCreateFor(web_contents_.get());
  if (!agent_host_ || !agent_host_->AttachClient(this)) {
    // DeveloperToolsAvailability policy, or a page DevTools may not inspect.
    agent_host_ = nullptr;
    Finish(std::nullopt);
    return;
  }
  SendCommand(kLayoutMetricsId, "Page.getLayoutMetrics", base::DictValue());
}

void FullPageCapture::SendCommand(int id,
                                  const std::string& method,
                                  base::DictValue params) {
  if (!agent_host_) {
    return;
  }
  base::DictValue command;
  command.Set("id", id);
  command.Set("method", method);
  command.Set("params", std::move(params));
  std::optional<std::string> json = base::WriteJson(command);
  if (!json) {
    Finish(std::nullopt);
    return;
  }
  agent_host_->DispatchProtocolMessage(this, base::as_byte_span(*json));
}

void FullPageCapture::DispatchProtocolMessage(
    content::DevToolsAgentHost* agent_host,
    base::span<const uint8_t> message) {
  std::string_view json(reinterpret_cast<const char*>(message.data()),
                        message.size());
  if (waiting_for_screenshot_) {
    // Events (no "id") may arrive while the capture runs; only the reply to
    // kScreenshotId is big. A cheap prefix check keeps events off the pool.
    if (json.find("\"id\":2") == std::string_view::npos) {
      return;
    }
    waiting_for_screenshot_ = false;
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::TaskPriority::USER_BLOCKING},
        base::BindOnce(&ParseScreenshotReply, std::string(json)),
        base::BindOnce(&FullPageCapture::OnScreenshotParsed,
                       weak_factory_.GetWeakPtr()));
    return;
  }
  std::optional<base::DictValue> reply =
      base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC);
  if (!reply) {
    return;
  }
  std::optional<int> id = reply->FindInt("id");
  if (!id || *id != kLayoutMetricsId) {
    return;  // An event.
  }
  const base::DictValue* result = reply->FindDict("result");
  if (!result) {
    Finish(std::nullopt);
    return;
  }
  OnLayoutMetrics(*result);
}

void FullPageCapture::OnLayoutMetrics(const base::DictValue& result) {
  const base::DictValue* content = result.FindDict("cssContentSize");
  if (!content || !web_contents_) {
    Finish(std::nullopt);
    return;
  }
  const double css_width = content->FindDouble("width").value_or(0);
  const double css_height = content->FindDouble("height").value_or(0);
  if (css_width < 1 || css_height < 1) {
    Finish(std::nullopt);
    return;
  }
  content::RenderWidgetHostView* view =
      web_contents_->GetRenderWidgetHostView();
  const double scale = view ? std::max(view->GetDeviceScaleFactor(), 1.0f) : 1;
  const double max_css = std::floor(kMaxDevicePixels / scale);
  const double width = std::min(std::ceil(css_width), max_css);
  const double height = std::min(std::ceil(css_height), max_css);
  cut_ = width < std::ceil(css_width) || height < std::ceil(css_height);
  expected_size_ = gfx::Size(static_cast<int>(std::round(width * scale)),
                             static_cast<int>(std::round(height * scale)));

  base::DictValue clip;
  clip.Set("x", 0);
  clip.Set("y", 0);
  clip.Set("width", width);
  clip.Set("height", height);
  clip.Set("scale", 1);
  base::DictValue params;
  params.Set("format", "png");
  params.Set("captureBeyondViewport", true);
  params.Set("fromSurface", true);
  params.Set("clip", std::move(clip));
  waiting_for_screenshot_ = true;
  SendCommand(kScreenshotId, "Page.captureScreenshot", std::move(params));
}

void FullPageCapture::OnScreenshotParsed(
    std::optional<std::vector<uint8_t>> png) {
  if (!png || png->empty()) {
    Finish(std::nullopt);
    return;
  }
  Result result;
  result.png = std::move(*png);
  result.size = expected_size_;
  result.cut = cut_;
  Finish(std::move(result));
}

void FullPageCapture::AgentHostClosed(content::DevToolsAgentHost* agent_host) {
  // The page went away (or the host was force-closed); do not detach.
  agent_host_ = nullptr;
  Finish(std::nullopt);
}

bool FullPageCapture::IsTrusted() {
  // In-process browser code, like the DevTools window itself.
  return true;
}

bool FullPageCapture::MayReadLocalFiles() {
  return false;
}

bool FullPageCapture::MayWriteLocalFiles() {
  return false;
}

std::string FullPageCapture::GetTypeForMetrics() {
  return "Other";
}

void FullPageCapture::Detach() {
  if (agent_host_) {
    scoped_refptr<content::DevToolsAgentHost> host = std::move(agent_host_);
    host->DetachClient(this);
  }
}

void FullPageCapture::Finish(std::optional<Result> result) {
  // Detach right away: the page is laid out at its normal size again.
  Detach();
  if (callback_) {
    std::move(callback_).Run(std::move(result));
  }
}

}  // namespace orbverse::screenshot
