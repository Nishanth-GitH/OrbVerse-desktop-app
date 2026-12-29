// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SettingsOrbverseSearchFieldElement} from './orbverse_search_field.js';

export function getHtml(this: SettingsOrbverseSearchFieldElement) {
  return html`<!--_html_template_start_-->
<label id="field">
  <svg viewBox="0 0 24 24" aria-hidden="true" fill="none"
      stroke="currentColor" stroke-width="2" stroke-linecap="round"
      stroke-linejoin="round">
    <circle cx="11" cy="11" r="8"></circle>
    <path d="m21 21-4.3-4.3"></path>
  </svg>
  <input id="input" type="search" placeholder="$i18n{searchPrompt}"
      aria-label="$i18n{searchPrompt}" spellcheck="false" autocomplete="off"
      @input="${this.onOrbverseSearchInput_}">
</label>
<!--_html_template_end_-->`;
}
