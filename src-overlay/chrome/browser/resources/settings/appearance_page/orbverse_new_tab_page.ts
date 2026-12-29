// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

/**
 * @fileoverview 'settings-orbverse-new-tab-page' is Settings, Appearance,
 * New tab page (design/pictures/SettingsNewTab.png): what the new tab page
 * shows. The same switches as the page's Customise panel, kept in profile
 * prefs (registered by //chrome/browser/orbverse/ntp, allowlisted for
 * settingsPrivate) so both places always agree: logo, search bar,
 * shortcuts (and whether they are your own or the most visited sites),
 * recently closed, tab groups and the background picture. A picture of the
 * person's own is chosen in Customise, on the page itself.
 */

import '../controls/settings_toggle_button.js';
import '../settings_page/settings_subpage.js';

import {PrefService} from '/shared/settings/prefs2/pref_service.js';
import {PrefServiceObserverMixinLit} from '/shared/settings/prefs2/pref_service_observer_mixin_lit.js';
import {I18nMixinLit} from 'chrome://resources/cr_elements/i18n_mixin_lit.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {SettingsViewMixinLit} from '../settings_page/settings_view_mixin_lit.js';

import {getCss} from './orbverse_new_tab_page.css.js';
import {getHtml} from './orbverse_new_tab_page.html.js';

type PrefObject<T> = chrome.settingsPrivate.PrefObject<T>;

// Profile prefs (chrome/browser/orbverse/ntp/ntp_prefs.h and
// chrome/browser/new_tab_page/prefs/ntp_pref_names.h).
export const ORBVERSE_NTP_PREFS = {
  logo: 'orbverse.ntp.logo_visible',
  searchBox: 'orbverse.ntp.search_box_visible',
  shortcuts: 'ntp.shortcust_visible',
  customLinks: 'ntp.custom_links_visible',
  recentlyClosed: 'orbverse.ntp.recently_closed_visible',
  tabGroups: 'orbverse.ntp.tab_groups_visible',
  background: 'orbverse.ntp.background',
};

export interface OrbverseNtpBackground {
  value: string;
  name: string;
}

const SettingsOrbverseNewTabPageElementBase = SettingsViewMixinLit(
    I18nMixinLit(PrefServiceObserverMixinLit(CrLitElement)));

export class SettingsOrbverseNewTabPageElement extends
    SettingsOrbverseNewTabPageElementBase {
  static get is() {
    return 'settings-orbverse-new-tab-page';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      shortcutsPref_: {type: Object},
      customLinksPref_: {type: Object},
      backgroundPref_: {type: Object},
    };
  }

  protected accessor shortcutsPref_: PrefObject<boolean>|undefined =
      undefined;
  protected accessor customLinksPref_: PrefObject<boolean>|undefined =
      undefined;
  protected accessor backgroundPref_: PrefObject<string>|undefined =
      undefined;

  override connectedCallback() {
    super.connectedCallback();
    this.mirrorPrefs({
      [ORBVERSE_NTP_PREFS.shortcuts]: 'shortcutsPref_',
      [ORBVERSE_NTP_PREFS.customLinks]: 'customLinksPref_',
      [ORBVERSE_NTP_PREFS.background]: 'backgroundPref_',
    });
  }

  protected areShortcutsShown_(): boolean {
    return !!this.shortcutsPref_?.value;
  }

  protected areCustomLinksShown_(): boolean {
    return !!this.customLinksPref_?.value;
  }

  protected onOrbverseShortcutKindClick_(e: Event) {
    const value = (e.currentTarget as HTMLElement).dataset['value'] || '';
    PrefService.getInstance().setPrefValue(
        ORBVERSE_NTP_PREFS.customLinks, value === 'true');
  }

  // None, Winter, Dusk and Pines; "Your picture" only while one is in use
  // (it is chosen on the page itself).
  protected getBackgrounds_(): OrbverseNtpBackground[] {
    const backgrounds: OrbverseNtpBackground[] = [
      {value: 'none', name: this.i18n('orbverseNtpBackgroundNone')},
      {value: 'winter', name: this.i18n('orbverseNtpBackgroundWinter')},
      {value: 'dusk', name: this.i18n('orbverseNtpBackgroundDusk')},
      {value: 'pines', name: this.i18n('orbverseNtpBackgroundPines')},
    ];
    if (this.backgroundPref_?.value === 'own') {
      backgrounds.push(
          {value: 'own', name: this.i18n('orbverseNtpBackgroundOwn')});
    }
    return backgrounds;
  }

  protected isBackground_(value: string): boolean {
    return (this.backgroundPref_?.value || 'none') === value;
  }

  protected onOrbverseBackgroundClick_(e: Event) {
    const value = (e.currentTarget as HTMLElement).dataset['value'] || 'none';
    PrefService.getInstance().setPrefValue(
        ORBVERSE_NTP_PREFS.background, value);
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-orbverse-new-tab-page': SettingsOrbverseNewTabPageElement;
  }
}

customElements.define(
    SettingsOrbverseNewTabPageElement.is, SettingsOrbverseNewTabPageElement);
