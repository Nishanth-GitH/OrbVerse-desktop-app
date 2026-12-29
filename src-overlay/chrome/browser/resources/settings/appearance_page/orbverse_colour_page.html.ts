// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SettingsOrbverseColourPageElement} from './orbverse_colour_page.js';

export function getHtml(this: SettingsOrbverseColourPageElement) {
  return html`<!--_html_template_start_-->
<settings-subpage page-title="$i18n{orbverseColour}"
    route-path="${this.routePath}">
  <div class="cr-row first">
    <div id="tintLabel" class="flex cr-padded-text">
      $i18n{orbverseWindowTint}
    </div>
    <div id="tints" role="radiogroup" aria-labelledby="tintLabel">
      ${this.tints_.map(item => html`
        <button class="tint" role="radio" data-index="${item.index}"
            aria-checked="${this.isSelectedTint_(item.index)}"
            aria-label="${item.name}" title="${item.name}"
            @click="${this.onTintClick_}">
          <span class="dot"></span>
        </button>
      `)}
    </div>
  </div>
  <div class="cr-row" id="themeFolderRow">
    <div class="flex cr-padded-text">
      <div>$i18n{orbverseThemeFolder}</div>
      <div class="secondary">$i18n{orbverseThemeFolderSub}</div>
    </div>
    <cr-button @click="${this.onChooseThemeClick_}">
      $i18n{orbverseThemeChoose}
    </cr-button>
  </div>
  <div class="cr-row continuation secondary" id="storeNote">
    $i18n{orbverseThemeStoreNote}
  </div>
</settings-subpage>
<!--_html_template_end_-->`;
}
