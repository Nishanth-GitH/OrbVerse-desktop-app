// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {WelcomeAppElement} from './welcome_app.js';

export function getHtml(this: WelcomeAppElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<main>
  <h1>${this.i18n_('title')}</h1>
  <section ?hidden="${!this.canBeDefault_}">
    <h2>${this.i18n_('makeItYours')}</h2>
    <div class="row">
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
