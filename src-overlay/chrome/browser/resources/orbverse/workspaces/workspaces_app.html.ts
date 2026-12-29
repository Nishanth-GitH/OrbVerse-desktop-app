// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {WorkspacesAppElement} from './workspaces_app.js';

// Row icons: Lucide "layers" (ISC), drawn like the toolbar icons: 24 px
// canvas, stroke 1.5, shown at 16 px. Inlined in the template (the Lit
// template rules allow no helper functions in this file).
export function getHtml(this: WorkspacesAppElement) {
  // clang-format off
  return html`
<main>
  <header>
    <h1>${this.i18n_('title')}</h1>
    <div class="actions">
      <cr-button class="text" @click="${this.onNewClick_}"
          ?disabled="${!this.canAdd_()}">
        ${this.i18n_('newWorkspace')}
      </cr-button>
      <cr-button class="text" @click="${this.onImportClick_}"
          ?disabled="${!this.canAdd_()}">
        ${this.i18n_('import')}
      </cr-button>
      <cr-button class="text" @click="${this.onExportClick_}"
          ?disabled="${this.workspaces_.length === 0}">
        ${this.i18n_('export')}
      </cr-button>
    </div>
  </header>

  <span id="reorderHint" class="visually-hidden">
    ${this.i18n_('reorderHint')}
  </span>
  <div class="list" role="list" aria-describedby="reorderHint">
    ${this.creating_ ? html`
      <div class="row entering" role="listitem">
        <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
          <path d="M12.83 2.18a2 2 0 0 0-1.66 0L2.6 6.08a1 1 0 0 0 0 1.83l8.58 3.91a2 2 0 0 0 1.66 0l8.58-3.9a1 1 0 0 0 0-1.83z"></path>
          <path d="M2 12a1 1 0 0 0 .58.91l8.6 3.91a2 2 0 0 0 1.65 0l8.58-3.9A1 1 0 0 0 22 12"></path>
          <path d="M2 17a1 1 0 0 0 .58.91l8.6 3.91a2 2 0 0 0 1.65 0l8.58-3.9A1 1 0 0 0 22 17"></path>
        </svg>
        <cr-input id="newName" class="name-input"
            aria-label="${this.i18n_('nameLabel')}"
            @keydown="${this.onNewKeydown_}"
            @blur="${this.onNewBlur_}">
        </cr-input>
      </div>` : ''}
    ${this.workspaces_.map(item => html`
      <div class="row entering" role="listitem" tabindex="0"
          data-id="${item.id}" @keydown="${this.onRowKeydown_}"
          aria-current="${this.isCurrent_(item) ? 'true' : 'false'}">
        <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
          <path d="M12.83 2.18a2 2 0 0 0-1.66 0L2.6 6.08a1 1 0 0 0 0 1.83l8.58 3.91a2 2 0 0 0 1.66 0l8.58-3.9a1 1 0 0 0 0-1.83z"></path>
          <path d="M2 12a1 1 0 0 0 .58.91l8.6 3.91a2 2 0 0 0 1.65 0l8.58-3.9A1 1 0 0 0 22 12"></path>
          <path d="M2 17a1 1 0 0 0 .58.91l8.6 3.91a2 2 0 0 0 1.65 0l8.58-3.9A1 1 0 0 0 22 17"></path>
        </svg>
        <div class="text">
          ${this.renamingId_ === item.id ? html`
            <cr-input id="renameInput" class="name-input" .value="${item.name}"
                aria-label="${this.i18n_('nameLabel')}"
                @keydown="${this.onRenameKeydown_}"
                @blur="${this.onRenameBlur_}">
            </cr-input>` : html`
            <button class="name" data-id="${item.id}"
                aria-label="${this.i18n_('renameAria', item.name)}"
                @click="${this.onNameClick_}">${item.name}</button>
            <div class="sub">
              ${this.canSwitch_() ? item.description : this.i18n_('cantSave')}
            </div>`}
        </div>
        ${this.isCurrent_(item) ? html`
          <span class="current">${this.i18n_('current')}</span>` : html`
          <cr-button class="text open" data-id="${item.id}"
              ?disabled="${!this.canSwitch_()}"
              aria-label="${this.i18n_('openAria', item.name)}"
              @click="${this.onOpenClick_}">
            ${this.i18n_('open')}
          </cr-button>`}
        <cr-icon-button iron-icon="cr:close" data-id="${item.id}"
            title="${this.i18n_('deleteAria', item.name)}"
            aria-label="${this.i18n_('deleteAria', item.name)}"
            @click="${this.onDeleteClick_}">
        </cr-icon-button>
      </div>`)}
    ${this.deleted_.map(row => html`
      <div class="row undo" role="listitem">
        <span class="text">${this.i18n_('deleted', row.name)}</span>
        <cr-button class="text" data-id="${row.id}" @click="${this.onUndoClick_}">
          ${this.i18n_('undo')}
        </cr-button>
      </div>`)}
    ${this.workspaces_.length === 0 && this.deleted_.length === 0 &&
        !this.creating_ ? html`
      <div class="empty">${this.i18n_('empty')}</div>` : ''}
  </div>

  <div class="settings">
    <div class="setting">
      <div class="text">
        <div id="lazyLabel">${this.i18n_('lazyLoad')}</div>
        <div id="lazySub" class="sub">${this.i18n_('lazyLoadSub')}</div>
      </div>
      <cr-toggle ?checked="${this.settings_?.lazyLoad ?? true}"
          aria-labelledby="lazyLabel" aria-describedby="lazySub"
          @change="${this.onLazyLoadChange_}">
      </cr-toggle>
    </div>
    <div class="setting">
      <div class="text">
        <div id="confirmLabel">${this.i18n_('confirmDelete')}</div>
      </div>
      <cr-toggle ?checked="${this.settings_?.confirmDelete ?? false}"
          aria-labelledby="confirmLabel"
          @change="${this.onConfirmDeleteChange_}">
      </cr-toggle>
    </div>
    <div class="setting">
      <div class="text">
        <div id="shortcutsLabel">${this.i18n_('shortcuts')}</div>
        <div id="shortcutsSub" class="sub">${this.i18n_('shortcutsSub')}</div>
      </div>
      <cr-toggle ?checked="${this.settings_?.shortcutsEnabled ?? false}"
          aria-labelledby="shortcutsLabel" aria-describedby="shortcutsSub"
          @change="${this.onShortcutsChange_}">
      </cr-toggle>
    </div>
  </div>

  <p class="note">${this.i18n_('isolationNote')}</p>
  <p class="note">${this.i18n_('exportNote')}</p>

  <div class="status" role="status" aria-live="polite">
    ${this.statusText_ ? html`<span class="message">${this.statusText_}</span>`
                       : ''}
  </div>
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
