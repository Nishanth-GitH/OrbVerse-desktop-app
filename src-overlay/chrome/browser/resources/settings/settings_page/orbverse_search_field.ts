// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

/**
 * @fileoverview 'settings-orbverse-search-field' is the "Search settings"
 * field under a Settings page title (design/pictures/Settings.png,
 * SettingsNewTab.png). It does not search by itself: what is typed goes to
 * Chromium's own search field in the toolbar, which runs the search and
 * keeps the cursor, so search results, the URL ?search= parameter and the
 * search metrics work as before (settings-ui handles the
 * 'orbverse-settings-search' event). While a search runs, settings-ui sets
 * `orbverse-searching` and these fields hide, so the result list does not
 * show one under every section title.
 */

import {CrLitElement} from '//resources/lit/v3_0/lit.rollup.js';

import {getCss} from './orbverse_search_field.css.js';
import {getHtml} from './orbverse_search_field.html.js';

export class SettingsOrbverseSearchFieldElement extends CrLitElement {
  static get is() {
    return 'settings-orbverse-search-field';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  protected onOrbverseSearchInput_(e: Event) {
    const input = e.target as HTMLInputElement;
    const query = input.value;
    input.value = '';
    if (query) {
      this.fire('orbverse-settings-search', query);
    }
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'settings-orbverse-search-field': SettingsOrbverseSearchFieldElement;
  }
}

customElements.define(
    SettingsOrbverseSearchFieldElement.is, SettingsOrbverseSearchFieldElement);
