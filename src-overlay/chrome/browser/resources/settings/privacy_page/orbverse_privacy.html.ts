// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import type {SettingsOrbversePrivacyElement} from './orbverse_privacy.js';

export function getHtml(this: SettingsOrbversePrivacyElement) {
  return html`<!--_html_template_start_-->
<div class="cr-row first">
  <h2 class="cr-title-text">$i18n{orbverseProtectionsHeading}</h2>
</div>
<div class="cr-row" id="fingerprintingRow">
  <div class="flex cr-padded-text">
    <div>$i18n{orbverseFingerprinting}</div>
    <div class="secondary">$i18n{orbverseFingerprintingSub}</div>
  </div>
  <settings-dropdown-menu id="fingerprintingLevel"
      label="$i18n{orbverseFingerprinting}"
      pref-key="orbverse.security.fingerprinting_level"
      .menuOptions="${this.fingerprintingOptions_}">
  </settings-dropdown-menu>
</div>
<settings-toggle-button id="stripTrackingParams" class="hr"
    pref-key="orbverse.security.strip_tracking_params"
    label="$i18n{orbverseStripParams}"
    sub-label="$i18n{orbverseStripParamsSub}">
</settings-toggle-button>
<settings-toggle-button id="stripUtmParams" class="hr"
    pref-key="orbverse.security.strip_utm_params"
    label="$i18n{orbverseStripUtm}"
    sub-label="$i18n{orbverseStripUtmSub}">
</settings-toggle-button>
<settings-toggle-button id="globalPrivacyControl" class="hr"
    pref-key="universal_optout.enabled"
    label="$i18n{orbverseGpc}"
    sub-label="$i18n{orbverseGpcSub}">
</settings-toggle-button>
<div class="cr-row" id="protectionsExceptionsRow">
  <div class="flex cr-padded-text">
    <div>$i18n{orbverseProtectionsExceptions}</div>
    <div class="secondary">$i18n{orbverseProtectionsExceptionsSub}</div>
  </div>
</div>
${this.getExceptionSites_().length === 0 ? html`
  <div class="list-frame">
    <div class="list-item secondary">$i18n{orbverseProtectionsNoExceptions}</div>
  </div>
` : html`
  <div class="list-frame">
    ${this.getExceptionSites_().map(site => html`
      <div class="list-item">
        <div class="flex">${site}</div>
        <cr-button data-site="${site}" @click="${this.onResetSiteClick_}">
          $i18n{orbverseProtectionsReset}
        </cr-button>
      </div>
    `)}
  </div>
`}

<div class="cr-row first">
  <h2 class="cr-title-text">$i18n{orbverseSecurityHeading}</h2>
</div>
<settings-toggle-button id="safetyLists"
    pref-key="orbverse.security.safety_lists_enabled"
    label="$i18n{orbverseSafetyLists}"
    sub-label="$i18n{orbverseSafetyListsSub}">
</settings-toggle-button>
<settings-toggle-button id="enhancedSecurity" class="hr"
    pref-key="safebrowsing.javascript_optimizer_blocked_for_unfamiliar_sites"
    label="$i18n{orbverseEnhancedSecurity}"
    sub-label="$i18n{orbverseEnhancedSecuritySub}">
</settings-toggle-button>
<settings-toggle-button id="enhancedSecurityStrict" class="hr"
    pref-key="orbverse.security.enhanced_security_strict"
    label="$i18n{orbverseEnhancedSecurityStrict}"
    sub-label="$i18n{orbverseEnhancedSecurityStrictSub}"
    ?disabled="${!this.isBalancedOn_()}">
</settings-toggle-button>
<div class="cr-row" id="secureDnsModeRow">
  <div class="flex cr-padded-text">
    <div>$i18n{orbverseSecureDns}</div>
    <div class="secondary">$i18n{orbverseSecureDnsSub}</div>
  </div>
  <settings-dropdown-menu id="secureDnsMode" label="$i18n{orbverseSecureDns}"
      pref-key="dns_over_https.mode" .menuOptions="${this.dnsModeOptions_}">
  </settings-dropdown-menu>
</div>
<div class="cr-row" id="secureDnsProviderRow">
  <div class="flex cr-padded-text">
    <div>$i18n{orbverseSecureDnsProvider}</div>
    <div class="secondary">$i18n{orbverseSecureDnsProviderSub}</div>
  </div>
  <settings-dropdown-menu id="secureDnsProvider"
      label="$i18n{orbverseSecureDnsProvider}"
      pref-key="dns_over_https.templates"
      .menuOptions="${this.dnsProviderOptions_}">
  </settings-dropdown-menu>
</div>
<settings-toggle-button id="breachCheck" class="hr"
    pref-key="orbverse.security.breach_check_enabled"
    label="$i18n{orbverseBreachCheck}"
    sub-label="$i18n{orbverseBreachCheckSub}">
</settings-toggle-button>

<div class="cr-row first">
  <h2 class="cr-title-text">$i18n{orbverseClearOnExitHeading}</h2>
</div>
<settings-toggle-button id="clearOnExitCookies"
    pref-key="orbverse.security.clear_on_exit.cookies"
    label="$i18n{orbverseClearOnExitCookies}">
</settings-toggle-button>
<settings-toggle-button id="clearOnExitHistory" class="hr"
    pref-key="orbverse.security.clear_on_exit.history"
    label="$i18n{orbverseClearOnExitHistory}">
</settings-toggle-button>
<settings-toggle-button id="clearOnExitCache" class="hr"
    pref-key="orbverse.security.clear_on_exit.cache"
    label="$i18n{orbverseClearOnExitCache}">
</settings-toggle-button>
<div class="cr-row" id="forgetSitesRow">
  <div class="flex cr-padded-text">
    <div>$i18n{orbverseForgetSites}</div>
    <div class="secondary">$i18n{orbverseForgetSitesSub}</div>
  </div>
  <div class="secondary" aria-hidden="true">${this.getForgetSites_().length}</div>
</div>
${this.getForgetSites_().length === 0 ? html`
  <div class="list-frame">
    <div class="list-item secondary">$i18n{orbverseForgetSitesNone}</div>
  </div>
` : html`
  <div class="list-frame" role="list" id="forgetSitesList">
    ${this.getForgetSites_().map(site => html`
      <div class="list-item" role="listitem">
        <div aria-hidden="true"
            style="background-image: ${this.getSiteFavicon_(site)};
                   background-size: 16px; flex-shrink: 0; height: 16px;
                   margin-inline-end: 12px; width: 16px;"></div>
        <div class="flex cr-padded-text">${site}</div>
        <cr-button data-site="${site}"
            aria-label="${this.getForgetRemoveLabel_(site)}"
            @click="${this.onForgetRemoveClick_}">
          $i18n{orbverseForgetSitesRemove}
        </cr-button>
      </div>
    `)}
  </div>
`}
<!--_html_template_end_-->`;
}
