// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#include "chrome/browser/orbverse/security/safety/safety_blocking_page.h"

#include <string>
#include <utility>

#include "base/i18n/rtl.h"
#include "base/strings/escape.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "chrome/browser/orbverse/protections/orbverse_protections.h"
#include "chrome/grit/generated_resources.h"
#include "components/security_interstitials/content/security_interstitial_controller_client.h"
#include "components/security_interstitials/core/common_string_util.h"
#include "components/security_interstitials/core/controller_client.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace orbverse::security {

namespace {

std::string Html(int message_id) {
  return base::EscapeForHTML(l10n_util::GetStringUTF8(message_id));
}

// docs/DESIGN.md "Error page": max 480 wide, top padding 150, 24 px caution
// triangle, 28/34 title, 15/23 body in `dim`, `fill` pill buttons 36 high,
// error code in a monospace 12 px `dim`. Dark and light themes follow the
// system. Self-contained: no external resources, no network.
constexpr char kPageTemplate[] = R"html(<!doctype html>
<html dir="$DIR"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>$PAGE_TITLE</title>
<style>
:root{color-scheme:dark light;--bg:#1b1b1b;--ink:#f2f2f2;--dim:#a8a8a8;
--fill:#2b2b2b;--fill-hover:#353535;--caution:#f5a524;--line:#2f2f2f}
@media (prefers-color-scheme:light){:root{--bg:#f7f7f7;--ink:#161616;
--dim:#5f5f5f;--fill:#e8e8e8;--fill-hover:#dedede;--caution:#9a4d00;
--line:#e0e0e0}}
html,body{margin:0;background:var(--bg);color:var(--ink);
font:15px/23px "Geist","Segoe UI Variable Text","Segoe UI",system-ui,sans-serif}
main{max-width:480px;margin:0 auto;padding:150px 24px 48px}
svg{display:block;color:var(--caution)}
h1{font-size:28px;line-height:34px;font-weight:600;margin:16px 0 12px}
p{margin:0 0 12px;color:var(--dim)}
.buttons{display:flex;gap:8px;flex-wrap:wrap;margin-top:24px}
button{height:36px;padding:0 16px;border:0;border-radius:18px;
background:var(--fill);color:var(--ink);font:inherit;font-size:14px;
cursor:pointer}
button:hover{background:var(--fill-hover)}
button:focus-visible{outline:2px solid var(--ink);outline-offset:2px}
#details{display:none;margin-top:24px;padding-top:16px;
border-top:1px solid var(--line)}
#details.open{display:block}
a{color:var(--ink)}
code{font:12px/18px "Geist Mono",Consolas,monospace;color:var(--dim)}
</style></head>
<body><main>
<svg width="24" height="24" viewBox="0 0 24 24" fill="none"
stroke="currentColor" stroke-width="1.5" stroke-linecap="round"
stroke-linejoin="round" aria-hidden="true"><path d="m21.73 18-8-14a2 2 0 0
0-3.48 0l-8 14A2 2 0 0 0 4 21h16a2 2 0 0 0 1.73-3"/><path d="M12 9v4"/>
<path d="M12 17h.01"/></svg>
<h1>$TITLE</h1>
<p>$BODY</p>
<div class="buttons">
<button id="back" autofocus>$GO_BACK</button>
<button id="toggle" aria-expanded="false" aria-controls="details">$DETAILS</button>
</div>
<div id="details" role="region">
<p>$DETAILS_TEXT</p>
<p>$HOMEPAGE_LINE</p>
<div class="buttons"><button id="proceed">$PROCEED</button></div>
<p><code>ORBVERSE_SAFETY_LIST_BLOCKED</code></p>
</div>
</main>
<script>
(function(){
  function send(name){
    var c=window.certificateErrorPageController;
    if(c&&typeof c[name]==='function'){c[name]();}
  }
  document.getElementById('back').onclick=function(){send('dontProceed');};
  document.getElementById('proceed').onclick=function(){send('proceed');};
  var report=document.getElementById('report');
  if(report){report.onclick=function(e){e.preventDefault();
    send('openHelpCenter');};}
  var toggle=document.getElementById('toggle');
  toggle.onclick=function(){
    var d=document.getElementById('details');
    var open=d.classList.toggle('open');
    toggle.setAttribute('aria-expanded',open?'true':'false');
    if(open){send('showMoreSection');}
  };
})();
</script>
</body></html>
)html";

void Fill(std::string& html, std::string_view key, const std::string& value) {
  base::ReplaceSubstringsAfterOffset(&html, 0, key, value);
}

}  // namespace

// static
const security_interstitials::SecurityInterstitialPage::TypeID
    SafetyBlockingPage::kTypeForTesting = &SafetyBlockingPage::kTypeForTesting;

SafetyBlockingPage::SafetyBlockingPage(
    content::WebContents* web_contents,
    const GURL& request_url,
    const SafetyListMatch& match,
    std::unique_ptr<security_interstitials::SecurityInterstitialControllerClient>
        controller)
    : security_interstitials::SecurityInterstitialPage(
          web_contents,
          request_url,
          std::move(controller)),
      match_(match) {}

SafetyBlockingPage::~SafetyBlockingPage() = default;

std::string SafetyBlockingPage::GetHTMLContents() {
  std::string html(kPageTemplate);
  const std::u16string host =
      security_interstitials::common_string_util::GetFormattedHostName(
          request_url());
  const std::u16string list_name = base::UTF8ToUTF16(
      match_.list_title.empty() ? match_.list_id : match_.list_title);
  // Values are escaped; keys are replaced longest first where they share a
  // prefix ($DETAILS_TEXT before $DETAILS).
  Fill(html, "$DIR", base::i18n::IsRTL() ? "rtl" : "ltr");
  Fill(html, "$PAGE_TITLE", Html(IDS_ORBVERSE_SAFETY_PAGE_TITLE));
  Fill(html, "$TITLE", Html(IDS_ORBVERSE_SAFETY_TITLE));
  Fill(html, "$BODY", Html(IDS_ORBVERSE_SAFETY_BODY));
  Fill(html, "$GO_BACK", Html(IDS_ORBVERSE_SAFETY_GO_BACK));
  Fill(html, "$DETAILS_TEXT",
       base::EscapeForHTML(l10n_util::GetStringFUTF8(
           IDS_ORBVERSE_SAFETY_DETAILS_TEXT, host, list_name)));
  Fill(html, "$DETAILS", Html(IDS_ORBVERSE_SAFETY_DETAILS));
  Fill(html, "$HOMEPAGE_LINE",
       GURL(match_.list_homepage).SchemeIs(url::kHttpsScheme)
           ? "<a id=\"report\" href=\"#\">" +
                 Html(IDS_ORBVERSE_SAFETY_REPORT) + "</a>"
           : std::string());
  Fill(html, "$PROCEED", Html(IDS_ORBVERSE_SAFETY_PROCEED));
  return html;
}

void SafetyBlockingPage::OnInterstitialClosing() {}

void SafetyBlockingPage::CommandReceived(const std::string& command) {
  int cmd = 0;
  if (!base::StringToInt(command, &cmd)) {
    return;
  }
  switch (cmd) {
    case security_interstitials::CMD_DONT_PROCEED:
      controller()->GoBack();
      break;
    case security_interstitials::CMD_PROCEED:
      // A per-site exception, as for "Protections for this site" (kept in
      // memory only in private windows); undo in Settings or the lock menu.
      orbverse::protections::SetEnabled(
          web_contents()->GetBrowserContext(), request_url(),
          /*enabled=*/false, orbverse::protections::Feature::kSafetyLists);
      controller()->Reload();
      break;
    case security_interstitials::CMD_OPEN_HELP_CENTER: {
      const GURL homepage(match_.list_homepage);
      if (homepage.SchemeIs(url::kHttpsScheme)) {
        controller()->OpenUrlInNewForegroundTab(homepage);
      }
      break;
    }
    default:
      break;
  }
}

security_interstitials::SecurityInterstitialPage::TypeID
SafetyBlockingPage::GetTypeForTesting() {
  return kTypeForTesting;
}

void SafetyBlockingPage::PopulateInterstitialStrings(
    base::DictValue& load_time_data) {
  // Unused: GetHTMLContents() builds the page itself.
}

}  // namespace orbverse::security
