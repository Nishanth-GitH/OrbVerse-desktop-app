// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SettingsOrbverseNewTabPageElement} from './orbverse_new_tab_page.js';

export function getHtml(this: SettingsOrbverseNewTabPageElement) {
  return html`<!--_html_template_start_-->
<settings-subpage page-title="$i18n{orbverseNtpTitle}"
    route-path="${this.routePath}">
  <settings-toggle-button class="first" id="logo"
      pref-key="orbverse.ntp.logo_visible" label="$i18n{orbverseNtpLogo}">
  </settings-toggle-button>
  <settings-toggle-button id="searchBox"
      pref-key="orbverse.ntp.search_box_visible"
      label="$i18n{orbverseNtpSearchBar}">
  </settings-toggle-button>
  <settings-toggle-button id="shortcuts" pref-key="ntp.shortcust_visible"
      label="$i18n{orbverseNtpShortcuts}">
  </settings-toggle-button>
  <div class="cr-row" id="shortcutKindRow"
      ?hidden="${!this.areShortcutsShown_()}">
    <div id="shortcutKindLabel" class="flex cr-padded-text">
      $i18n{orbverseNtpShortcutsShow}
    </div>
    <div class="orbverse-segments" role="radiogroup"
        aria-labelledby="shortcutKindLabel">
      <button role="radio" data-value="true"
          aria-checked="${this.areCustomLinksShown_()}"
          @click="${this.onOrbverseShortcutKindClick_}">
        $i18n{orbverseNtpShortcutsOwn}
      </button>
      <button role="radio" data-value="false"
          aria-checked="${!this.areCustomLinksShown_()}"
          @click="${this.onOrbverseShortcutKindClick_}">
        $i18n{orbverseNtpShortcutsVisited}
      </button>
    </div>
  </div>
  <settings-toggle-button id="recentlyClosed"
      pref-key="orbverse.ntp.recently_closed_visible"
      label="$i18n{orbverseNtpRecentlyClosed}">
  </settings-toggle-button>
  <settings-toggle-button id="tabGroups"
      pref-key="orbverse.ntp.tab_groups_visible"
      label="$i18n{orbverseNtpTabGroups}">
  </settings-toggle-button>
  <div class="cr-row" id="backgroundRow">
    <div id="backgroundLabel" class="flex cr-padded-text">
      $i18n{orbverseNtpBackground}
    </div>
    <div class="orbverse-segments" role="radiogroup"
        aria-labelledby="backgroundLabel">
      ${this.getBackgrounds_().map(item => html`
        <button role="radio" data-value="${item.value}"
            aria-checked="${this.isBackground_(item.value)}"
            @click="${this.onOrbverseBackgroundClick_}">
          ${item.name}
        </button>
      `)}
    </div>
  </div>
  <div class="cr-row continuation secondary" id="ownPictureNote">
    $i18n{orbverseNtpOwnPictureNote}
  </div>
</settings-subpage>
<!--_html_template_end_-->`;
}
