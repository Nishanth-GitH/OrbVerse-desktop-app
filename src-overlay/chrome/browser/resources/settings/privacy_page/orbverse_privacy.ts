// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

/**
 * @fileoverview 'settings-orbverse-privacy' holds Orbverse's own privacy and
 * security rows on Settings > Privacy and security
 * (docs/SECURITY-SPEED-PLAN.md section 15, design SettingsPrivacy.png):
 * Protections defaults and exceptions, fingerprinting protection, link
 * cleaning, dangerous-site warnings, Enhanced security, Secure DNS mode and
 * provider, breach check, and what to delete when Orbverse closes. Every row
 * is a pref; the prefs are registered in
 * chrome/browser/orbverse/security/orbverse_pref_defaults.cc.
 *
 * "Sites forgotten when closed" (docs/FEATURES-EXTRAS-PLAN.md 6a) lists
 * orbverse.security.forget_on_close_sites. Sites are added from the
 * lock-icon bubble (it knows the registrable domain); Remove here takes the
 * site off the list and undoes the "delete cookies when Orbverse closes"
 * exception the bubble set, only if that exception is still session-only.
 */

import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import '../controls/settings_dropdown_menu.js';
import '../controls/settings_toggle_button.js';

import {PrefService} from '/shared/settings/prefs2/pref_service.js';
import {PrefServiceObserverMixinLit} from '/shared/settings/prefs2/pref_service_observer_mixin_lit.js';
import {getCss as getCrSharedStyleCss} from 'chrome://resources/cr_elements/cr_shared_style_lit.css.js';
import {I18nMixinLit} from 'chrome://resources/cr_elements/i18n_mixin_lit.js';
import {getFaviconForPageURL} from 'chrome://resources/js/icon.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import type {DropdownMenuOptionList} from '../controls/settings_dropdown_menu.js';
import {getCss as getSettingsSharedCss} from '../settings_shared_lit.css.js';
import {ContentSetting, ContentSettingsTypes, SiteSettingSource} from '../site_settings/constants.js';
import {SiteSettingsBrowserProxyImpl} from '../site_settings/site_settings_browser_proxy.js';

import {getHtml} from './orbverse_privacy.html.js';

/** Pref names (orbverse_security_prefs.h, orbverse_protections.h). */
export const OrbversePrefs = {
  FINGERPRINTING_LEVEL: 'orbverse.security.fingerprinting_level',
  STRIP_TRACKING_PARAMS: 'orbverse.security.strip_tracking_params',
  STRIP_UTM_PARAMS: 'orbverse.security.strip_utm_params',
  SAFETY_LISTS: 'orbverse.security.safety_lists_enabled',
  ENHANCED_SECURITY_STRICT: 'orbverse.security.enhanced_security_strict',
  BREACH_CHECK: 'orbverse.security.breach_check_enabled',
  CLEAR_ON_EXIT_COOKIES: 'orbverse.security.clear_on_exit.cookies',
  CLEAR_ON_EXIT_HISTORY: 'orbverse.security.clear_on_exit.history',
  CLEAR_ON_EXIT_CACHE: 'orbverse.security.clear_on_exit.cache',
  PROTECTIONS_SITES: 'orbverse.protections.sites',
  FORGET_ON_CLOSE_SITES: 'orbverse.security.forget_on_close_sites',
  // Chromium's "JavaScript optimisation: blocked on unfamiliar sites"
  // (ungoogled moved it out of Safe Browsing): Enhanced security "Balanced".
  ENHANCED_SECURITY_BALANCED:
      'safebrowsing.javascript_optimizer_blocked_for_unfamiliar_sites',
  DNS_MODE: 'dns_over_https.mode',
  DNS_TEMPLATES: 'dns_over_https.templates',
};

/**
 * DNS-over-HTTPS providers offered in the picker. Quad9 is the default
 * (chrome/browser/orbverse: security/0004, kOrbverseDefaultDohTemplate).
 * Any other template (set through Security > Use secure DNS > Custom) shows
 * as "Custom". Provider names are brand names and are not translated.
 */
const DOH_PROVIDERS: DropdownMenuOptionList = [
  {name: 'Quad9', value: 'https://dns.quad9.net/dns-query'},
  {name: 'Cloudflare', value: 'https://chrome.cloudflare-dns.com/dns-query'},
  {name: 'Mullvad', value: 'https://dns.mullvad.net/dns-query'},
  {name: 'NextDNS', value: 'https://chromium.dns.nextdns.io'},
];

type ProtectionsSites = Record<string, Record<string, boolean>>;

const SettingsOrbversePrivacyElementBase =
    I18nMixinLit(PrefServiceObserverMixinLit(CrLitElement));

export class SettingsOrbversePrivacyElement extends
    SettingsOrbversePrivacyElementBase {
  static get is() {
    return 'settings-orbverse-privacy';
  }

  static override get styles() {
    return [
      getCrSharedStyleCss(),
      getSettingsSharedCss(),
    ];
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      fingerprintingOptions_: {type: Array},
      dnsModeOptions_: {type: Array},
      dnsProviderOptions_: {type: Array},
      sitesPref_: {type: Object},
      balancedPref_: {type: Object},
      forgetSitesPref_: {type: Object},
    };
  }

  protected accessor fingerprintingOptions_: DropdownMenuOptionList = [];
  protected accessor dnsModeOptions_: DropdownMenuOptionList = [];
  protected accessor dnsProviderOptions_: DropdownMenuOptionList =
      DOH_PROVIDERS;
  protected accessor sitesPref_:
      chrome.settingsPrivate.PrefObject<ProtectionsSites>|undefined;
  protected accessor balancedPref_:
      chrome.settingsPrivate.PrefObject<boolean>|undefined;
  protected accessor forgetSitesPref_:
      chrome.settingsPrivate.PrefObject<string[]>|undefined;

  override connectedCallback() {
    super.connectedCallback();

    this.fingerprintingOptions_ = [
      {name: this.i18n('orbverseLevelOff'), value: 0},
      {name: this.i18n('orbverseLevelStandard'), value: 1},
      {name: this.i18n('orbverseLevelStrict'), value: 2},
    ];
    this.dnsModeOptions_ = [
      {name: this.i18n('orbverseSecureDnsAutomatic'), value: 'automatic'},
      {name: this.i18n('orbverseSecureDnsSecure'), value: 'secure'},
      {name: this.i18n('orbverseSecureDnsOff'), value: 'off'},
    ];
    this.mirrorPref(OrbversePrefs.PROTECTIONS_SITES, 'sitesPref_');
    this.mirrorPref(OrbversePrefs.ENHANCED_SECURITY_BALANCED, 'balancedPref_');
    this.mirrorPref(OrbversePrefs.FORGET_ON_CLOSE_SITES, 'forgetSitesPref_');
  }

  /** Whether Enhanced security "Balanced" is on (Strict builds on it). */
  protected isBalancedOn_(): boolean {
    return !!this.balancedPref_ && this.balancedPref_.value === true;
  }

  /** Sites with at least one Orbverse protection turned off. */
  protected getExceptionSites_(): string[] {
    const sites: ProtectionsSites =
        (this.sitesPref_ && this.sitesPref_.value) || {};
    return Object.keys(sites)
        .filter(site => {
          const features = sites[site];
          return !!features && Object.keys(features).length > 0;
        })
        .sort();
  }

  /** Sites forgotten when their last tab closes, sorted. */
  protected getForgetSites_(): string[] {
    const sites = (this.forgetSitesPref_ && this.forgetSitesPref_.value) || [];
    return [...sites].sort();
  }

  /** Favicon of a site key ("example.com"). */
  protected getSiteFavicon_(site: string): string {
    return getFaviconForPageURL(`https://${site}/`, false);
  }

  protected getForgetRemoveLabel_(site: string): string {
    return this.i18n('orbverseForgetSitesRemoveLabel', site);
  }

  /**
   * Stops forgetting the clicked site: removes it from the list, then resets
   * the session-only cookie exception the lock-icon bubble set for it
   * ("[*.]site" or "site"). A Block or Allow the user chose since is kept.
   */
  protected async onForgetRemoveClick_(e: Event) {
    const site = (e.currentTarget as HTMLElement).dataset['site'];
    if (!site || !this.forgetSitesPref_) {
      return;
    }
    const sites = (this.forgetSitesPref_.value || []).filter(s => s !== site);
    PrefService.getInstance().setPrefValue(
        OrbversePrefs.FORGET_ON_CLOSE_SITES, sites);

    const proxy = SiteSettingsBrowserProxyImpl.getInstance();
    const exceptions =
        await proxy.getExceptionList(ContentSettingsTypes.COOKIES);
    for (const exception of exceptions) {
      if (exception.incognito ||
          exception.setting !== ContentSetting.SESSION_ONLY ||
          exception.source !== SiteSettingSource.PREFERENCE ||
          (exception.origin !== `[*.]${site}` && exception.origin !== site)) {
        continue;
      }
      proxy.resetCategoryPermissionForPattern(
          exception.origin, exception.embeddingOrigin,
          ContentSettingsTypes.COOKIES, /*incognito=*/ false);
    }
  }

  /** Turns every protection back on for the clicked site. */
  protected onResetSiteClick_(e: Event) {
    const site = (e.currentTarget as HTMLElement).dataset['site'];
    if (!site || !this.sitesPref_) {
      return;
    }
    const sites: ProtectionsSites = {...(this.sitesPref_.value || {})};
    delete sites[site];
    PrefService.getInstance().setPrefValue(
        OrbversePrefs.PROTECTIONS_SITES, sites);
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-orbverse-privacy': SettingsOrbversePrivacyElement;
  }
}

customElements.define(
    SettingsOrbversePrivacyElement.is, SettingsOrbversePrivacyElement);
