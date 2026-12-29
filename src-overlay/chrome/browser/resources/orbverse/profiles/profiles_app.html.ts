// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {ProfilesAppElement} from './profiles_app.js';

// Row icons: Lucide "user" (ISC): 24 px canvas, stroke 1.5, shown at 16 px.
// Inlined in the template (the Lit template rules allow no helper
// functions in this file).
export function getHtml(this: ProfilesAppElement) {
  // clang-format off
  return html`
<main>
  <header>
    <h1>${this.i18n_('title')}</h1>
    <div class="actions">
      <cr-button class="text" @click="${this.onAddClick_}">
        ${this.i18n_('addProfile')}
      </cr-button>
    </div>
  </header>

  <div class="list" role="list">
    ${this.profiles_.map(item => html`
      <div class="row entering" role="listitem"
          aria-current="${item.isCurrent ? 'true' : 'false'}">
        <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
          <path d="M19 21v-2a4 4 0 0 0-4-4H9a4 4 0 0 0-4 4v2"></path>
          <circle cx="12" cy="7" r="4"></circle>
        </svg>
        <div class="text">
          ${this.renamingKey_ === item.pathKey ? html`
            <cr-input id="renameInput" class="name-input" .value="${item.name}"
                aria-label="${this.i18n_('nameLabel')}"
                @keydown="${this.onRenameKeydown_}"
                @blur="${this.onRenameBlur_}">
            </cr-input>` : html`
            <button class="name" data-key="${item.pathKey}"
                aria-label="${this.i18n_('renameAria', item.name)}"
                @click="${this.onNameClick_}">${item.name}</button>
            <div class="sub">${item.description}</div>`}
        </div>
        ${item.isCurrent ? html`
          <span class="current">${this.i18n_('current')}</span>` : html`
          <cr-button class="text open" data-key="${item.pathKey}"
              aria-label="${this.i18n_('openAria', item.name)}"
              @click="${this.onOpenClick_}">
            ${this.i18n_('open')}
          </cr-button>`}
        <cr-icon-button iron-icon="cr:close" data-key="${item.pathKey}"
            title="${this.i18n_('deleteAria', item.name)}"
            aria-label="${this.i18n_('deleteAria', item.name)}"
            @click="${this.onDeleteClick_}">
        </cr-icon-button>
      </div>`)}
  </div>

  <div class="settings">
    <div class="setting">
      <div class="text">
        <div id="pickerLabel">${this.i18n_('showPicker')}</div>
      </div>
      <cr-toggle ?checked="${this.showPicker_}" aria-labelledby="pickerLabel"
          @change="${this.onShowPickerChange_}">
      </cr-toggle>
    </div>
  </div>

  <p class="note">${this.i18n_('localNote')}</p>
</main>

<cr-dialog id="confirm" @cancel="${this.onConfirmCancel_}">
  <div slot="title">
    ${this.pendingDelete_ ?
        this.i18n_('deleteTitle', this.pendingDelete_.name) : ''}
  </div>
  <div slot="body">${this.i18n_('deleteBody')}</div>
  <div slot="button-container">
    <cr-button class="cancel-button" @click="${this.onConfirmCancelClick_}">
      ${this.i18n_('cancel')}
    </cr-button>
    <cr-button class="action-button" @click="${this.onConfirmDeleteClick_}">
      ${this.i18n_('deleteButton')}
    </cr-button>
  </div>
</cr-dialog>`;
  // clang-format on
}
