// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

/**
 * @fileoverview 'settings-orbverse-colour-page' is Settings, Appearance,
 * Colour (design/pictures/SettingsColour.png): the window tint, nine hues
 * from the tab group colours. A hue is Chromium's user colour, which the
 * Orbverse colour mixer mixes into base, fill, pop and sel (ui/0012); Grey
 * clears it, for the plain monochrome palette. Themes from a folder are
 * loaded on the Extensions page.
 */

import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import '../settings_page/settings_subpage.js';

import {I18nMixinLit} from 'chrome://resources/cr_elements/i18n_mixin_lit.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {OpenWindowProxyImpl} from 'chrome://resources/js/open_window_proxy.js';

import {SettingsViewMixinLit} from '../settings_page/settings_view_mixin_lit.js';

import {AppearanceBrowserProxyImpl} from './appearance_browser_proxy.js';
import type {AppearanceBrowserProxy} from './appearance_browser_proxy.js';
import {getCss} from './orbverse_colour_page.css.js';
import {getHtml} from './orbverse_colour_page.html.js';

export interface OrbverseTint {
  // Index sent to the browser: 0 grey (no tint), then blue, red, yellow,
  // green, pink, purple, cyan, orange (tab group order).
  index: number;
  name: string;
}

const SettingsOrbverseColourPageElementBase =
    SettingsViewMixinLit(I18nMixinLit(CrLitElement));

export class SettingsOrbverseColourPageElement extends
    SettingsOrbverseColourPageElementBase {
  static get is() {
    return 'settings-orbverse-colour-page';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      tints_: {type: Array},
      selectedTint_: {type: Number},
    };
  }

  protected accessor tints_: OrbverseTint[] = [
    {index: 0, name: this.i18n('orbverseTintGrey')},
    {index: 1, name: this.i18n('orbverseTintBlue')},
    {index: 2, name: this.i18n('orbverseTintRed')},
    {index: 3, name: this.i18n('orbverseTintYellow')},
    {index: 4, name: this.i18n('orbverseTintGreen')},
    {index: 5, name: this.i18n('orbverseTintPink')},
    {index: 6, name: this.i18n('orbverseTintPurple')},
    {index: 7, name: this.i18n('orbverseTintCyan')},
    {index: 8, name: this.i18n('orbverseTintOrange')},
  ];
  protected accessor selectedTint_: number = 0;
  private browserProxy_: AppearanceBrowserProxy =
      AppearanceBrowserProxyImpl.getInstance();

  override connectedCallback() {
    super.connectedCallback();
    this.browserProxy_.getOrbverseWindowTint().then(index => {
      this.selectedTint_ = index;
    });
  }

  protected isSelectedTint_(index: number): boolean {
    return index === this.selectedTint_;
  }

  protected onTintClick_(e: Event) {
    const index =
        parseInt((e.currentTarget as HTMLElement).dataset['index'] || '0', 10);
    this.selectedTint_ = index;
    this.browserProxy_.setOrbverseWindowTint(index);
  }

  protected onChooseThemeClick_() {
    OpenWindowProxyImpl.getInstance().openUrl('chrome://extensions');
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-orbverse-colour-page': SettingsOrbverseColourPageElement;
  }
}

customElements.define(
    SettingsOrbverseColourPageElement.is, SettingsOrbverseColourPageElement);
