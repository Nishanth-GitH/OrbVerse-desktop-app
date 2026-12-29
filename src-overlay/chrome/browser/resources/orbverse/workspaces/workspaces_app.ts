// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// orbverse://workspaces (design/pictures-new/Workspaces.png,
// docs/WORKSPACES-PROFILES-PLAN.md 7.4, 12, 13).

import '/strings.m.js';
import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import 'chrome://resources/cr_elements/cr_icon_button/cr_icon_button.js';
import 'chrome://resources/cr_elements/cr_input/cr_input.js';
import 'chrome://resources/cr_elements/cr_toggle/cr_toggle.js';
import 'chrome://resources/cr_elements/icons.html.js';

import type {CrDialogElement} from 'chrome://resources/cr_elements/cr_dialog/cr_dialog.js';
import type {CrInputElement} from 'chrome://resources/cr_elements/cr_input/cr_input.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {WorkspacesBrowserProxy} from './browser_proxy.js';
import {ImportStatus, WorkspaceState} from './workspaces.mojom-webui.js';
import type {Settings, WorkspaceSummary} from './workspaces.mojom-webui.js';
import {getCss} from './workspaces_app.css.js';
import {getHtml} from './workspaces_app.html.js';

// The service keeps a deleted workspace for 8 s (WorkspaceService).
const UNDO_MS = 8000;
const STATUS_MS = 6000;

export interface DeletedRow {
  id: string;
  name: string;
}

export class WorkspacesAppElement extends CrLitElement {
  static get is() {
    return 'workspaces-app';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      workspaces_: {type: Array},
      settings_: {type: Object},
      deleted_: {type: Array},
      creating_: {type: Boolean},
      renamingId_: {type: String},
      statusText_: {type: String},
      pendingDelete_: {type: Object},
    };
  }

  protected accessor workspaces_: WorkspaceSummary[] = [];
  protected accessor settings_: Settings|null = null;
  protected accessor deleted_: DeletedRow[] = [];
  protected accessor creating_: boolean = false;
  protected accessor renamingId_: string = '';
  protected accessor statusText_: string = '';
  protected accessor pendingDelete_: WorkspaceSummary|null = null;

  private proxy_: WorkspacesBrowserProxy = WorkspacesBrowserProxy.getInstance();
  private listenerIds_: number[] = [];
  private statusTimer_: number = 0;
  private undoTimers_: Map<string, number> = new Map();

  override connectedCallback() {
    super.connectedCallback();
    const router = this.proxy_.callbackRouter;
    this.listenerIds_.push(
        router.onWorkspacesChanged.addListener(
            (workspaces: WorkspaceSummary[]) => {
              this.workspaces_ = workspaces;
            }),
        router.onSettingsChanged.addListener((settings: Settings) => {
          this.settings_ = settings;
        }));
    this.proxy_.handler.getWorkspaces().then(({workspaces}) => {
      this.workspaces_ = workspaces;
    });
    this.proxy_.handler.getSettings().then(({settings}) => {
      this.settings_ = settings;
    });
  }

  override disconnectedCallback() {
    super.disconnectedCallback();
    for (const id of this.listenerIds_) {
      this.proxy_.callbackRouter.removeListener(id);
    }
    this.listenerIds_ = [];
  }

  // Template helpers --------------------------------------------------------

  protected i18n_(key: string, ...args: string[]): string {
    return args.length ? loadTimeData.getStringF(key, ...args) :
                         loadTimeData.getString(key);
  }

  protected isCurrent_(workspace: WorkspaceSummary): boolean {
    return workspace.state === WorkspaceState.kCurrent;
  }

  protected canSwitch_(): boolean {
    return !this.settings_ || this.settings_.canSave;
  }

  protected canAdd_(): boolean {
    return !this.settings_ || this.settings_.canAdd;
  }

  // Header ------------------------------------------------------------------

  protected async onNewClick_() {
    this.creating_ = true;
    await this.updateComplete;
    this.shadowRoot?.querySelector<CrInputElement>('#newName')?.focus();
  }

  protected async onNewKeydown_(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      this.creating_ = false;
      return;
    }
    if (e.key !== 'Enter') {
      return;
    }
    const input = e.target as CrInputElement;
    const name = input.value.trim();
    this.creating_ = false;
    await this.proxy_.handler.createWorkspace(name);
  }

  protected async onImportClick_() {
    const {result} = await this.proxy_.handler.importWorkspaces();
    if (result.status !== ImportStatus.kCancelled) {
      this.showStatus_(result.message);
    }
  }

  protected async onExportClick_() {
    const {message} = await this.proxy_.handler.exportWorkspaces();
    if (message) {
      this.showStatus_(message);
    }
  }

  private showStatus_(text: string) {
    this.statusText_ = text;
    clearTimeout(this.statusTimer_);
    this.statusTimer_ = setTimeout(() => {
      this.statusText_ = '';
    }, STATUS_MS);
  }

  // Rows --------------------------------------------------------------------

  protected onOpenClick_(e: Event) {
    const id = (e.currentTarget as HTMLElement).dataset['id'];
    if (id) {
      this.proxy_.handler.openWorkspace(id);
    }
  }

  protected async onNameClick_(e: Event) {
    const id = (e.currentTarget as HTMLElement).dataset['id'];
    if (!id) {
      return;
    }
    this.renamingId_ = id;
    await this.updateComplete;
    const input =
        this.shadowRoot?.querySelector<CrInputElement>('#renameInput');
    if (input) {
      input.focus();
      input.select();
    }
  }

  protected onNewBlur_() {
    this.creating_ = false;
  }

  protected async onRenameKeydown_(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      this.renamingId_ = '';
      return;
    }
    if (e.key !== 'Enter') {
      return;
    }
    await this.commitRename_(e.target as CrInputElement);
  }

  protected async onRenameBlur_(e: Event) {
    await this.commitRename_(e.target as CrInputElement);
  }

  private async commitRename_(input: CrInputElement) {
    const id = this.renamingId_;
    if (!id) {
      return;
    }
    this.renamingId_ = '';
    const name = input.value.trim();
    if (name) {
      await this.proxy_.handler.renameWorkspace(id, name);
    }
  }

  protected onRowKeydown_(e: KeyboardEvent) {
    const row = e.currentTarget as HTMLElement;
    const id = row.dataset['id'];
    if (!id || this.renamingId_) {
      return;
    }
    if (e.key === 'F2') {
      e.preventDefault();
      this.renamingId_ = id;
      return;
    }
    if (e.altKey && e.shiftKey && (e.key === 'ArrowUp' || e.key === 'ArrowDown')) {
      e.preventDefault();
      const index = this.workspaces_.findIndex(w => w.id === id);
      const next = e.key === 'ArrowUp' ? index - 1 : index + 1;
      if (index >= 0 && next >= 0 && next < this.workspaces_.length) {
        this.proxy_.handler.moveWorkspace(id, next);
      }
    }
  }

  protected onDeleteClick_(e: Event) {
    const id = (e.currentTarget as HTMLElement).dataset['id'];
    const workspace = this.workspaces_.find(w => w.id === id);
    if (!workspace) {
      return;
    }
    if (this.settings_ && this.settings_.confirmDelete) {
      this.pendingDelete_ = workspace;
      this.shadowRoot?.querySelector<CrDialogElement>('#confirm')?.showModal();
      return;
    }
    this.deleteWorkspace_(workspace);
  }

  protected onConfirmDeleteClick_() {
    const workspace = this.pendingDelete_;
    this.closeConfirm_();
    if (workspace) {
      this.deleteWorkspace_(workspace);
    }
  }

  protected onConfirmCancel_() {
    this.closeConfirm_();
  }

  protected onConfirmCancelClick_() {
    this.closeConfirm_();
  }

  private closeConfirm_() {
    this.pendingDelete_ = null;
    this.shadowRoot?.querySelector<CrDialogElement>('#confirm')?.close();
  }

  private async deleteWorkspace_(workspace: WorkspaceSummary) {
    const {ok} = await this.proxy_.handler.deleteWorkspace(workspace.id);
    if (!ok) {
      return;
    }
    this.deleted_ = [...this.deleted_, {id: workspace.id, name: workspace.name}];
    this.undoTimers_.set(workspace.id, setTimeout(() => {
      this.dropDeleted_(workspace.id);
    }, UNDO_MS));
  }

  protected async onUndoClick_(e: Event) {
    const id = (e.currentTarget as HTMLElement).dataset['id'];
    if (!id) {
      return;
    }
    this.dropDeleted_(id);
    await this.proxy_.handler.undoDelete(id);
  }

  private dropDeleted_(id: string) {
    clearTimeout(this.undoTimers_.get(id));
    this.undoTimers_.delete(id);
    this.deleted_ = this.deleted_.filter(row => row.id !== id);
  }

  // Settings ----------------------------------------------------------------

  protected onLazyLoadChange_(e: CustomEvent<boolean>) {
    this.proxy_.handler.setLazyLoad(e.detail);
  }

  protected onConfirmDeleteChange_(e: CustomEvent<boolean>) {
    this.proxy_.handler.setConfirmDelete(e.detail);
  }

  protected onShortcutsChange_(e: CustomEvent<boolean>) {
    this.proxy_.handler.setShortcutsEnabled(e.detail);
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'workspaces-app': WorkspacesAppElement;
  }
}

customElements.define(WorkspacesAppElement.is, WorkspacesAppElement);
