// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {WelcomeAppElement} from './welcome_app.js';

export function getHtml(this: WelcomeAppElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<main>
  <h1>${this.i18n_('title')}</h1>
  <section>
    <h2>${this.i18n_('makeItYours')}</h2>
    <div class="row" ?hidden="${!this.canBeDefault_}">
      <div class="text">
        <span>${this.i18n_('defaultBrowser')}</span>
        <span class="secondary" id="settingsOpened"
            ?hidden="${!this.settingsOpened_ || this.isDefault_}">
          ${this.i18n_('settingsOpened')}
        </span>
      </div>
      <span class="done" id="isDefault" role="status"
          ?hidden="${!this.isDefault_}">
        <!-- Lucide "check" (ISC), 16 px, stroke 1.5 -->
        <svg class="icon" viewBox="0 0 24 24" aria-hidden="true">
          <path d="M20 6 9 17l-5-5"></path>
        </svg>
        ${this.i18n_('isDefault')}
      </span>
      <cr-button id="makeDefault" ?hidden="${this.isDefault_}"
          @click="${this.onMakeDefaultClick_}">
        ${this.i18n_('makeDefault')}
      </cr-button>
    </div>
    <!-- docs/ADBLOCK-PLAN.md 4.1: "Block ads and trackers", already on. -->
    <div class="row">
      <div class="text">
        <span id="adblockLabel">${this.i18n_('adblock')}</span>
        <span class="secondary static">${this.i18n_('adblockSublabel')}</span>
      </div>
      <cr-toggle id="adblockToggle" aria-labelledby="adblockLabel"
          ?checked="${this.adblockEnabled_}"
          @change="${this.onAdblockChange_}">
      </cr-toggle>
    </div>
  </section>
  <footer>
    <cr-button id="startBrowsing" class="action-button"
        @click="${this.onStartBrowsingClick_}">
      ${this.i18n_('startBrowsing')}
    </cr-button>
  </footer>
</main>
<!--_html_template_end_-->`;
  // clang-format on
}
