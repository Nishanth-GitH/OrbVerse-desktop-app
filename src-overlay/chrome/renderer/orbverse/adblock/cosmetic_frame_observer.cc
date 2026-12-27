// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/renderer/orbverse/adblock/cosmetic_frame_observer.h"

#include <optional>
#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/strings/string_number_conversions.h"
#include "base/values.h"
#include "content/public/renderer/render_frame.h"
#include "gin/converter.h"
#include "third_party/blink/public/platform/browser_interface_broker_proxy.h"
#include "third_party/blink/public/platform/scheduler/web_agent_group_scheduler.h"
#include "third_party/blink/public/platform/task_type.h"
#include "third_party/blink/public/platform/web_isolated_world_info.h"
#include "third_party/blink/public/platform/web_security_origin.h"
#include "third_party/blink/public/platform/web_string.h"
#include "third_party/blink/public/platform/web_url.h"
#include "third_party/blink/public/web/web_css_origin.h"
#include "third_party/blink/public/web/web_document.h"
#include "third_party/blink/public/web/web_local_frame.h"
#include "third_party/blink/public/web/web_script_source.h"
#include "url/gurl.h"
#include "v8/include/v8-local-handle.h"
#include "v8/include/v8-value.h"

namespace orbverse_adblock {

namespace {

// Isolated world for the collector. Chrome allocates extension worlds
// upwards from ISOLATED_WORLD_ID_EXTENSIONS (a few dozen at most), so a
// fixed high id cannot collide; it must stay below blink's
// kEmbedderWorldIdLimit (1 << 29).
constexpr int32_t kWorldId = 1 << 20;
constexpr char kWorldOrigin[] = "chrome://orbverse-adblock";

constexpr int kFastPolls = 20;  // Every 500 ms for the first 10 s.
constexpr base::TimeDelta kFastPollInterval = base::Milliseconds(500);
constexpr base::TimeDelta kSlowPollInterval = base::Seconds(2);
constexpr size_t kMaxSelectorLength = 4096;

// Collects classes and ids of the page (written for Orbverse; no page
// access beyond reading the DOM). Runs in the isolated world.
constexpr char kCollectorScript[] = R"js(
(function () {
  'use strict';
  if (window.__orbCosmetic) { return; }
  const MAX = 1000;
  const seenClasses = new Set();
  const seenIds = new Set();
  let newClasses = [];
  let newIds = [];
  function collect(el) {
    const id = el.id;
    if (typeof id === 'string' && id && !seenIds.has(id)) {
      seenIds.add(id);
      newIds.push(id);
    }
    const list = el.classList;
    if (list) {
      for (const c of list) {
        if (!seenClasses.has(c)) {
          seenClasses.add(c);
          newClasses.push(c);
        }
      }
    }
  }
  function scan(root) {
    if (!root || root.nodeType !== 1) { return; }
    collect(root);
    for (const el of root.querySelectorAll('[id],[class]')) { collect(el); }
  }
  let pending = [];
  let scheduled = false;
  function flush() {
    scheduled = false;
    const nodes = pending;
    pending = [];
    for (const n of nodes) { scan(n); }
  }
  const root = document.documentElement;
  scan(root);
  new MutationObserver((records) => {
    for (const r of records) {
      if (r.type === 'attributes') {
        if (r.target.nodeType === 1) { collect(r.target); }
      } else {
        for (const n of r.addedNodes) {
          if (n.nodeType === 1) { pending.push(n); }
        }
      }
    }
    if (!scheduled && pending.length) {
      scheduled = true;
      setTimeout(flush, 50);
    }
  }).observe(root, {childList: true, subtree: true, attributes: true,
                    attributeFilter: ['id', 'class']});
  window.__orbCosmetic = {
    drain() {
      const c = newClasses.splice(0, MAX);
      const i = newIds.splice(0, MAX);
      return (c.length || i.length) ? JSON.stringify([c, i]) : '';
    },
    count(json) {
      let n = 0;
      try {
        for (const s of JSON.parse(json)) {
          try { n += document.querySelectorAll(s).length; } catch (e) {}
        }
      } catch (e) {}
      return String(n);
    },
  };
})();
)js";

void EnsureIsolatedWorld() {
  static bool initialized = false;
  if (initialized) {
    return;
  }
  initialized = true;
  blink::WebIsolatedWorldInfo info;
  info.security_origin =
      blink::WebSecurityOrigin::Create(GURL(kWorldOrigin));
  // An empty CSP so the page's CSP does not apply to the collector.
  info.content_security_policy = blink::WebString::FromUtf8("");
  info.human_readable_name = blink::WebString::FromUtf8("Orbverse ad blocker");
  blink::SetIsolatedWorldInfo(kWorldId, info);
}

// A selector from a filter list goes into a stylesheet; reject anything
// that could end the rule and add CSS of its own.
bool IsSafeSelector(std::string_view selector) {
  return !selector.empty() && selector.size() <= kMaxSelectorLength &&
         selector.find_first_of("{};") == std::string_view::npos &&
         selector.front() != '@';
}

std::string ToJsonList(const std::vector<std::string>& items) {
  base::ListValue list;
  for (const std::string& item : items) {
    list.Append(item);
  }
  return base::WriteJson(list).value_or("[]");
}

}  // namespace

CosmeticFrameObserver::CosmeticFrameObserver(content::RenderFrame* render_frame)
    : content::RenderFrameObserver(render_frame) {
  poll_timer_.SetTaskRunner(
      render_frame->GetTaskRunner(blink::TaskType::kInternalDefault));
}

CosmeticFrameObserver::~CosmeticFrameObserver() = default;

void CosmeticFrameObserver::OnDestruct() {
  delete this;
}

mojom::CosmeticResources* CosmeticFrameObserver::GetResources() {
  if (!resources_.is_bound() || !resources_.is_connected()) {
    resources_.reset();
    render_frame()->GetBrowserInterfaceBroker().GetInterface(
        resources_.BindNewPipeAndPassReceiver());
  }
  return resources_.get();
}

void CosmeticFrameObserver::DidCreateDocumentElement() {
  poll_timer_.Stop();
  weak_factory_.InvalidateWeakPtrs();
  active_ = false;
  generic_ = false;
  polls_ = 0;
  exceptions_.clear();
  specific_selectors_.clear();

  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  const GURL url = GURL(frame->GetDocument().Url());
  if (!url.SchemeIsHTTPOrHTTPS()) {
    return;
  }

  mojom::CosmeticPayloadPtr payload;
  // Sync on purpose: scriptlets must run before the page's own scripts.
  if (!GetResources()->GetForUrl(url, &payload) || !payload ||
      !payload->enabled) {
    return;
  }
  active_ = true;

  if (!payload->scriptlets.empty()) {
    // Main world, wrapped so a failing scriptlet cannot break the page.
    frame->ExecuteScript(blink::WebScriptSource(blink::WebString::FromUtf8(
        "(function(){try{\n" + payload->scriptlets + "\n}catch(e){}})();")));
  }

  InsertHideRules(payload->hide_selectors);
  specific_selectors_ = std::move(payload->hide_selectors);
  exceptions_ = std::move(payload->exceptions);

  if (!payload->generichide) {
    generic_ = true;
    EnsureIsolatedWorld();
    frame->ExecuteScriptInIsolatedWorld(
        kWorldId,
        blink::WebScriptSource(blink::WebString::FromUtf8(kCollectorScript)),
        blink::BackForwardCacheAware::kAllow);
    poll_timer_.Start(FROM_HERE, kFastPollInterval,
                      base::BindRepeating(&CosmeticFrameObserver::Poll,
                                          base::Unretained(this)));
  }
}

void CosmeticFrameObserver::DidDispatchDOMContentLoadedEvent() {
  if (generic_) {
    // The collector world exists now; count the specific rules once.
    std::vector<std::string> specific;
    specific.swap(specific_selectors_);
    CountAndReport(specific);
    Poll();
  }
}

void CosmeticFrameObserver::DidFinishLoad() {
  if (generic_) {
    Poll();
  }
}

void CosmeticFrameObserver::InsertHideRules(
    const std::vector<std::string>& selectors) {
  std::string css;
  std::vector<std::string> inserted;
  for (const std::string& selector : selectors) {
    if (!IsSafeSelector(selector)) {
      continue;
    }
    // One rule per selector: an invalid selector only drops its own rule.
    css += selector;
    css += "{display:none!important}\n";
    inserted.push_back(selector);
  }
  if (css.empty()) {
    return;
  }
  render_frame()->GetWebFrame()->GetDocument().InsertStyleSheet(
      blink::WebString::FromUtf8(css), nullptr, blink::WebCssOrigin::kUser);
  CountAndReport(inserted);
}

void CosmeticFrameObserver::Poll() {
  if (!active_ || !generic_) {
    return;
  }
  if (++polls_ == kFastPolls) {
    poll_timer_.Start(FROM_HERE, kSlowPollInterval,
                      base::BindRepeating(&CosmeticFrameObserver::Poll,
                                          base::Unretained(this)));
  }
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  v8::Isolate* isolate = frame->GetAgentGroupScheduler()->Isolate();
  v8::HandleScope handle_scope(isolate);
  v8::Local<v8::Value> result = frame->ExecuteScriptInIsolatedWorldAndReturnValue(
      kWorldId,
      blink::WebScriptSource(blink::WebString::FromUtf8(
          "window.__orbCosmetic ? window.__orbCosmetic.drain() : ''")),
      blink::BackForwardCacheAware::kAllow);
  std::string json;
  if (result.IsEmpty() || !gin::Converter<std::string>::FromV8(isolate, result,
                                                               &json) ||
      json.empty()) {
    return;
  }
  std::optional<base::Value> parsed =
      base::JSONReader::Read(json, base::JSON_PARSE_RFC);
  if (!parsed || !parsed->is_list() || parsed->GetList().size() != 2) {
    return;
  }
  std::vector<std::string> classes;
  std::vector<std::string> ids;
  for (size_t i = 0; i < 2; ++i) {
    const base::Value& part = parsed->GetList()[i];
    if (!part.is_list()) {
      return;
    }
    for (const base::Value& item : part.GetList()) {
      if (item.is_string()) {
        (i == 0 ? classes : ids).push_back(item.GetString());
      }
    }
  }
  GetResources()->HiddenSelectors(
      classes, ids, exceptions_,
      base::BindOnce(&CosmeticFrameObserver::OnHiddenSelectors,
                     weak_factory_.GetWeakPtr()));
}

void CosmeticFrameObserver::OnHiddenSelectors(
    const std::vector<std::string>& selectors) {
  if (!active_ || selectors.empty()) {
    return;
  }
  InsertHideRules(selectors);
}

void CosmeticFrameObserver::CountAndReport(
    const std::vector<std::string>& selectors) {
  if (selectors.empty() || !generic_) {
    // Without the collector there is no isolated world to count in; the
    // count only feeds the shield number, so skipping it is harmless.
    return;
  }
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  v8::Isolate* isolate = frame->GetAgentGroupScheduler()->Isolate();
  v8::HandleScope handle_scope(isolate);
  v8::Local<v8::Value> result = frame->ExecuteScriptInIsolatedWorldAndReturnValue(
      kWorldId,
      blink::WebScriptSource(blink::WebString::FromUtf8(
          "window.__orbCosmetic ? window.__orbCosmetic.count(" +
          base::WriteJson(base::Value(ToJsonList(selectors))).value_or("'[]'") +
          ") : '0'")),
      blink::BackForwardCacheAware::kAllow);
  std::string text;
  int count = 0;
  if (result.IsEmpty() ||
      !gin::Converter<std::string>::FromV8(isolate, result, &text) ||
      !base::StringToInt(text, &count)) {
    return;
  }
  if (count > 0) {
    GetResources()->ReportHidden(static_cast<uint32_t>(count), 0);
  }
}

}  // namespace orbverse_adblock
