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
#include "third_party/blink/public/common/associated_interfaces/associated_interface_provider.h"
#include "third_party/blink/public/platform/scheduler/web_agent_group_scheduler.h"
#include "third_party/blink/public/platform/task_type.h"
#include "third_party/blink/public/platform/web_isolated_world_info.h"
#include "third_party/blink/public/platform/web_security_origin.h"
#include "third_party/blink/public/platform/web_string.h"
#include "third_party/blink/public/platform/web_url.h"
#include "third_party/blink/public/web/web_css_origin.h"
#include "third_party/blink/public/web/web_document.h"
#include "third_party/blink/public/web/web_frame.h"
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
  };
})();
)js";

// Counts the elements a list of selectors hides (for the shield number).
// Runs in the isolated world before the other scripts.
constexpr char kBaseScript[] = R"js(
(function () {
  'use strict';
  if (window.__orbCount) { return; }
  window.__orbCount = function (json) {
    let n = 0;
    try {
      for (const s of JSON.parse(json)) {
        try { n += document.querySelectorAll(s).length; } catch (e) {}
      }
    } catch (e) {}
    return String(n);
  };
})();
)js";

// Procedural cosmetic filters (uBO `:has-text`, `:upward`, `:remove()`, ...;
// docs/ADBLOCK-PLAN.md 2.6). Written for Orbverse. Input: adblock-rust
// procedural-filter objects `{selector: [{type, arg}...], action?}` (the
// bridge splits procedural selectors into steps, see rs/src/procedural.rs).
// Runs in the isolated world: it reads the page's DOM and hides, removes or
// restyles matching elements, re-running (throttled) when the DOM changes.
// A filter that throws is switched off; errors are reported so the browser
// can stop running content scripts on a site that keeps failing.
constexpr char kProceduralScript[] = R"js(
(function () {
  'use strict';
  if (window.__orbProcedural) { return; }
  const MAX_NODES = 5000;
  let filters = [];
  let handled = [];
  let hidden = 0;
  let errors = 0;
  let scheduled = false;
  let lastRun = 0;
  let tmpId = 0;

  function regexOf(arg) {
    const m = /^\/(.+)\/([imsu]*)$/.exec(arg);
    return m ? new RegExp(m[1], m[2]) : null;
  }
  function textMatcher(arg) {
    const re = regexOf(arg);
    return re ? (s) => re.test(s) : (s) => s.includes(arg);
  }
  function valueMatcher(arg) {
    const re = regexOf(arg);
    return re ? (s) => re.test(s) : (s) => s === arg;
  }
  function unquote(s) {
    s = s.trim();
    return (s.length >= 2 && s[0] === '"' && s[s.length - 1] === '"') ?
        s.slice(1, -1) : s;
  }
  function uniq(set) { return Array.from(set); }

  function cssStep(nodes, arg) {
    if (/^\s*[+~]/.test(arg)) {
      // Sibling combinators: mark each node and query from the document.
      const out = new Set();
      for (const el of nodes) {
        const id = 'p' + (++tmpId);
        el.setAttribute('data-orb-p', id);
        try {
          for (const r of document.querySelectorAll(
                   '[data-orb-p="' + id + '"]' + arg)) {
            out.add(r);
          }
        } finally {
          el.removeAttribute('data-orb-p');
        }
      }
      return uniq(out);
    }
    if (/^\s/.test(arg) || /^>/.test(arg)) {
      const out = new Set();
      for (const el of nodes) {
        for (const r of el.querySelectorAll(':scope' + arg)) { out.add(r); }
      }
      return uniq(out);
    }
    return nodes.filter((el) => el.matches(arg));
  }
  function matchesCss(nodes, arg, pseudo) {
    const i = arg.indexOf(':');
    if (i <= 0) { return []; }
    const prop = arg.slice(0, i).trim();
    const match = valueMatcher(arg.slice(i + 1).trim());
    return nodes.filter((el) =>
        match(getComputedStyle(el, pseudo).getPropertyValue(prop).trim()));
  }
  function matchesAttr(nodes, arg) {
    let name;
    let rest;
    arg = arg.trim();
    if (arg[0] === '/') {
      const end = arg.indexOf('/', 1);
      let j = end;
      while (j > 0 && arg[j - 1] === '\\') { j = arg.indexOf('/', j + 1); }
      if (j < 0) { return []; }
      const flagsEnd = arg.slice(j + 1).search(/[^imsu]/);
      const k = flagsEnd < 0 ? arg.length : j + 1 + flagsEnd;
      name = arg.slice(0, k);
      rest = arg.slice(k);
    } else {
      const eq = arg.indexOf('=');
      name = eq < 0 ? arg : arg.slice(0, eq);
      rest = eq < 0 ? '' : arg.slice(eq);
    }
    const nameMatch = valueMatcher(unquote(name));
    rest = rest.trim();
    const valueMatch = rest.startsWith('=') ?
        valueMatcher(unquote(rest.slice(1))) : null;
    return nodes.filter((el) => {
      for (const a of el.attributes) {
        if (nameMatch(a.name) && (!valueMatch || valueMatch(a.value))) {
          return true;
        }
      }
      return false;
    });
  }
  function upward(nodes, arg) {
    const out = new Set();
    const n = /^\d+$/.test(arg) ? parseInt(arg, 10) : 0;
    for (const el of nodes) {
      let p = null;
      if (n) {
        p = el;
        for (let i = 0; i < n && p; i++) { p = p.parentElement; }
      } else if (el.parentElement) {
        p = el.parentElement.closest(arg);
      }
      if (p && p !== document.documentElement && p !== document.body) {
        out.add(p);
      }
    }
    return uniq(out);
  }
  function xpath(nodes, arg) {
    const out = new Set();
    for (const el of nodes) {
      const r = document.evaluate(
          arg, el, null, XPathResult.ORDERED_NODE_SNAPSHOT_TYPE, null);
      for (let i = 0; i < r.snapshotLength; i++) {
        const x = r.snapshotItem(i);
        if (x && x.nodeType === 1) { out.add(x); }
      }
    }
    return uniq(out);
  }
  const OPS = {
    'css-selector': cssStep,
    'has-text': (nodes, arg) => {
      const m = textMatcher(arg);
      return nodes.filter((el) => m(el.textContent || ''));
    },
    'min-text-length': (nodes, arg) => {
      const n = parseInt(arg, 10);
      return nodes.filter((el) => (el.textContent || '').length >= n);
    },
    'matches-css': (nodes, arg) => matchesCss(nodes, arg, null),
    'matches-css-before': (nodes, arg) => matchesCss(nodes, arg, '::before'),
    'matches-css-after': (nodes, arg) => matchesCss(nodes, arg, '::after'),
    'matches-attr': matchesAttr,
    'matches-path': (nodes, arg) =>
        textMatcher(arg)(location.pathname + location.search) ? nodes : [],
    'upward': upward,
    'xpath': xpath,
  };

  // Returns true if the element no longer shows (counted for the shield).
  function act(el, action) {
    if (!action) {
      el.style.setProperty('display', 'none', 'important');
      return true;
    }
    switch (action.type) {
      case 'remove':
        el.remove();
        return true;
      case 'style':
        for (const decl of String(action.arg).split(';')) {
          const i = decl.indexOf(':');
          if (i > 0) {
            el.style.setProperty(
                decl.slice(0, i).trim(),
                decl.slice(i + 1).replace(/!\s*important/i, '').trim(),
                'important');
          }
        }
        return false;
      case 'remove-attr':
        el.removeAttribute(String(action.arg));
        return false;
      case 'remove-class':
        el.classList.remove(String(action.arg));
        return false;
    }
    return false;
  }

  function run() {
    scheduled = false;
    lastRun = Date.now();
    for (let i = 0; i < filters.length; i++) {
      const f = filters[i];
      if (!f) { continue; }
      try {
        let nodes = Array.from(document.querySelectorAll(f.selector[0].arg));
        for (let s = 1; s < f.selector.length && nodes.length; s++) {
          const op = OPS[f.selector[s].type];
          nodes = op ? op(nodes, f.selector[s].arg) : [];
          if (nodes.length > MAX_NODES) { nodes = nodes.slice(0, MAX_NODES); }
        }
        for (const el of nodes) {
          if (handled[i].has(el)) { continue; }
          handled[i].add(el);
          if (act(el, f.action)) { hidden++; }
        }
      } catch (e) {
        errors++;
        filters[i] = null;
      }
    }
  }
  function schedule() {
    if (scheduled) { return; }
    scheduled = true;
    const wait = Math.max(50, 250 - (Date.now() - lastRun));
    setTimeout(run, wait);
  }

  window.__orbProcedural = {
    start(list) {
      for (const json of list) {
        try {
          const f = JSON.parse(json);
          if (f && Array.isArray(f.selector) && f.selector.length &&
              f.selector[0].type === 'css-selector') {
            filters.push(f);
            handled.push(new WeakSet());
          }
        } catch (e) {
          errors++;
        }
      }
      if (!filters.length) { return; }
      new MutationObserver(schedule).observe(
          document.documentElement, {childList: true, subtree: true});
      document.addEventListener('DOMContentLoaded', run, {once: true});
      schedule();
    },
    // "<hidden> <errors>" since the last call.
    drain() {
      const out = hidden + ' ' + errors;
      hidden = 0;
      errors = 0;
      return out;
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
    render_frame()->GetRemoteAssociatedInterfaces()->GetInterface(&resources_);
  }
  return resources_.get();
}

GURL CosmeticFrameObserver::RulesUrl() const {
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  GURL url = GURL(frame->GetDocument().Url());
  if (url.SchemeIsHTTPOrHTTPS()) {
    return url;
  }
  if (!url.IsAboutBlank() && !url.IsAboutSrcdoc()) {
    return GURL();
  }
  // about:blank / about:srcdoc: the rules of the parent document, if it is
  // in this process (same origin) and an http(s) page.
  blink::WebFrame* parent = frame->Parent();
  if (!parent || !parent->IsWebLocalFrame()) {
    return GURL();
  }
  GURL parent_url = GURL(parent->ToWebLocalFrame()->GetDocument().Url());
  return parent_url.SchemeIsHTTPOrHTTPS() ? parent_url : GURL();
}

void CosmeticFrameObserver::DidCreateDocumentElement() {
  poll_timer_.Stop();
  weak_factory_.InvalidateWeakPtrs();
  active_ = false;
  generic_ = false;
  procedural_ = false;
  script_error_reported_ = false;
  polls_ = 0;
  exceptions_.clear();
  specific_selectors_.clear();

  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  const GURL url = RulesUrl();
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

  generic_ = !payload->generichide;
  procedural_ = !payload->procedural_actions.empty();
  if (generic_ || procedural_) {
    // The isolated world is needed for counting, generic hiding and
    // procedural filters.
    EnsureIsolatedWorld();
    if (!RunInIsolatedWorld(kBaseScript)) {
      ReportScriptError();
      generic_ = procedural_ = false;
    }
  }

  InsertHideRules(payload->hide_selectors);
  specific_selectors_ = std::move(payload->hide_selectors);
  exceptions_ = std::move(payload->exceptions);

  if (generic_ && !RunInIsolatedWorld(kCollectorScript)) {
    ReportScriptError();
    generic_ = false;
  }
  if (procedural_) {
    // Bound the work one page can get (uBO lists carry at most a few dozen
    // procedural rules per site).
    constexpr size_t kMaxProcedural = 500;
    if (payload->procedural_actions.size() > kMaxProcedural) {
      payload->procedural_actions.resize(kMaxProcedural);
    }
    if (!RunInIsolatedWorld(kProceduralScript) ||
        !RunInIsolatedWorld("window.__orbProcedural.start(" +
                            ToJsonList(payload->procedural_actions) + ");")) {
      ReportScriptError();
      procedural_ = false;
    }
  }
  if (generic_ || procedural_) {
    poll_timer_.Start(FROM_HERE, kFastPollInterval,
                      base::BindRepeating(&CosmeticFrameObserver::Poll,
                                          base::Unretained(this)));
  }
}

bool CosmeticFrameObserver::RunInIsolatedWorld(const std::string& script) {
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  v8::Isolate* isolate = frame->GetAgentGroupScheduler()->Isolate();
  v8::HandleScope handle_scope(isolate);
  // Each script ends by evaluating to undefined; an exception gives an empty
  // handle.
  v8::Local<v8::Value> result =
      frame->ExecuteScriptInIsolatedWorldAndReturnValue(
          kWorldId,
          blink::WebScriptSource(blink::WebString::FromUtf8(
              "(function(){try{" + script +
              "\n;return 'ok';}catch(e){return 'error';}})()")),
          blink::BackForwardCacheAware::kAllow);
  std::string text;
  return !result.IsEmpty() &&
         gin::Converter<std::string>::FromV8(isolate, result, &text) &&
         text == "ok";
}

void CosmeticFrameObserver::ReportScriptError() {
  if (script_error_reported_) {
    return;
  }
  script_error_reported_ = true;
  GetResources()->ReportContentScriptError();
}

void CosmeticFrameObserver::DidDispatchDOMContentLoadedEvent() {
  if (generic_ || procedural_) {
    // The collector world exists now; count the specific rules once.
    std::vector<std::string> specific;
    specific.swap(specific_selectors_);
    CountAndReport(specific);
    Poll();
  }
}

void CosmeticFrameObserver::DidFinishLoad() {
  if (generic_ || procedural_) {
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
  if (!active_ || (!generic_ && !procedural_)) {
    return;
  }
  if (++polls_ == kFastPolls) {
    poll_timer_.Start(FROM_HERE, kSlowPollInterval,
                      base::BindRepeating(&CosmeticFrameObserver::Poll,
                                          base::Unretained(this)));
  }
  if (procedural_) {
    PollProcedural();
  }
  if (!generic_) {
    return;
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

void CosmeticFrameObserver::PollProcedural() {
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  v8::Isolate* isolate = frame->GetAgentGroupScheduler()->Isolate();
  v8::HandleScope handle_scope(isolate);
  v8::Local<v8::Value> result =
      frame->ExecuteScriptInIsolatedWorldAndReturnValue(
          kWorldId,
          blink::WebScriptSource(blink::WebString::FromUtf8(
              "window.__orbProcedural ? window.__orbProcedural.drain() : ''")),
          blink::BackForwardCacheAware::kAllow);
  std::string text;
  if (result.IsEmpty() ||
      !gin::Converter<std::string>::FromV8(isolate, result, &text)) {
    return;
  }
  const size_t space = text.find(' ');
  int hidden = 0;
  int errors = 0;
  if (space == std::string::npos ||
      !base::StringToInt(std::string_view(text).substr(0, space), &hidden) ||
      !base::StringToInt(std::string_view(text).substr(space + 1), &errors)) {
    return;
  }
  if (hidden > 0) {
    GetResources()->ReportHidden(static_cast<uint32_t>(hidden), 0);
  }
  if (errors > 0) {
    ReportScriptError();
  }
}

void CosmeticFrameObserver::CountAndReport(
    const std::vector<std::string>& selectors) {
  if (selectors.empty() || (!generic_ && !procedural_)) {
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
          "window.__orbCount ? window.__orbCount(" +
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
