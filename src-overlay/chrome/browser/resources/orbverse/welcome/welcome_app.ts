// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// chrome://welcome (design/pictures/Welcome.png): the first tab on first run.
// "Make default" opens the system settings; Orbverse can never make itself
// the default browser. Nothing on this page needs an account or a network.

import '/strings.m.js';
import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import 'chrome://resources/cr_elements/cr_toggle/cr_toggle.js';

import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import type {WelcomeBrowserProxy} from './browser_proxy.js';
import {WelcomeBrowserProxyImpl} from './browser_proxy.js';
import type {DefaultBrowserState} from './welcome.mojom-webui.js';
import {getCss} from './welcome_app.css.js';
import {getHtml} from './welcome_app.html.js';

export class WelcomeAppElement extends CrLitElement {
  static get is() {
    return 'welcome-app';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      canBeDefault_: {type: Boolean},
      isDefault_: {type: Boolean},
      settingsOpened_: {type: Boolean},
      adblockEnabled_: {type: Boolean},
    };
  }

  protected accessor canBeDefault_: boolean = false;
  protected accessor isDefault_: boolean = false;
  protected accessor settingsOpened_: boolean = false;
  // On by default (docs/ADBLOCK-PLAN.md 4.1); read from the pref on load.
  protected accessor adblockEnabled_: boolean = true;

  private proxy_: WelcomeBrowserProxy = WelcomeBrowserProxyImpl.getInstance();
  // Coming back from Windows Settings focuses the window again.
  private onWindowFocus_ = () => this.refresh_();

  override connectedCallback() {
    super.connectedCallback();
    window.addEventListener('focus', this.onWindowFocus_);
    this.refresh_();
    this.proxy_.getAdblockEnabled().then(enabled => {
      this.adblockEnabled_ = enabled;
    });
  }

  override disconnectedCallback() {
    super.disconnectedCallback();
    window.removeEventListener('focus', this.onWindowFocus_);
  }

  private async refresh_() {
    this.applyState_(await this.proxy_.getDefaultBrowserState());
  }

  private applyState_(state: DefaultBrowserState|null) {
    if (!state) {
      return;
    }
    this.canBeDefault_ = state.canBeDefault;
    this.isDefault_ = state.isDefault;
  }

  protected i18n_(id: string): string {
    return loadTimeData.getString(id);
  }

  protected async onMakeDefaultClick_() {
    this.settingsOpened_ = true;
    this.applyState_(await this.proxy_.makeDefault());
  }

  protected onAdblockChange_(e: CustomEvent<boolean>) {
    this.adblockEnabled_ = e.detail;
    this.proxy_.setAdblockEnabled(e.detail);
  }

  protected onStartBrowsingClick_() {
    this.proxy_.startBrowsing();
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'welcome-app': WelcomeAppElement;
  }
}

customElements.define(WelcomeAppElement.is, WelcomeAppElement);
