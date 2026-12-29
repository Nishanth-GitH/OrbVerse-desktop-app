// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// orbverse://profiles (design/pictures-new/Profiles.png,
// docs/WORKSPACES-PROFILES-PLAN.md 11.4).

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

import {ProfilesBrowserProxy} from './browser_proxy.js';
import type {ProfileSummary} from './profiles.mojom-webui.js';
import {getCss} from './profiles_app.css.js';
import {getHtml} from './profiles_app.html.js';

export class ProfilesAppElement extends CrLitElement {
  static get is() {
    return 'profiles-app';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      profiles_: {type: Array},
      showPicker_: {type: Boolean},
      renamingKey_: {type: String},
      pendingDelete_: {type: Object},
    };
  }

  protected accessor profiles_: ProfileSummary[] = [];
  protected accessor showPicker_: boolean = false;
  protected accessor renamingKey_: string = '';
  protected accessor pendingDelete_: ProfileSummary|null = null;

  private proxy_: ProfilesBrowserProxy = ProfilesBrowserProxy.getInstance();
  private listenerIds_: number[] = [];

  override connectedCallback() {
    super.connectedCallback();
    const router = this.proxy_.callbackRouter;
    this.listenerIds_.push(
        router.onProfilesChanged.addListener((profiles: ProfileSummary[]) => {
          this.profiles_ = profiles;
        }),
        router.onShowPickerOnStartupChanged.addListener((on: boolean) => {
          this.showPicker_ = on;
        }));
    this.proxy_.handler.getProfiles().then(({profiles}) => {
      this.profiles_ = profiles;
    });
    this.proxy_.handler.getShowPickerOnStartup().then(({on}) => {
      this.showPicker_ = on;
    });
  }

  override disconnectedCallback() {
    super.disconnectedCallback();
    for (const id of this.listenerIds_) {
      this.proxy_.callbackRouter.removeListener(id);
    }
    this.listenerIds_ = [];
  }

  protected i18n_(key: string, ...args: string[]): string {
    return args.length ? loadTimeData.getStringF(key, ...args) :
                         loadTimeData.getString(key);
  }

  protected onAddClick_() {
    this.proxy_.handler.addProfile();
  }

  protected onOpenClick_(e: Event) {
    const key = (e.currentTarget as HTMLElement).dataset['key'];
    if (key) {
      this.proxy_.handler.openProfile(key);
    }
  }

  protected async onNameClick_(e: Event) {
    const key = (e.currentTarget as HTMLElement).dataset['key'];
    if (!key) {
      return;
    }
    this.renamingKey_ = key;
    await this.updateComplete;
    const input =
        this.shadowRoot?.querySelector<CrInputElement>('#renameInput');
    if (input) {
      input.focus();
      input.select();
    }
  }

  protected async onRenameKeydown_(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      this.renamingKey_ = '';
      return;
    }
    if (e.key === 'Enter') {
      await this.commitRename_(e.target as CrInputElement);
    }
  }

  protected async onRenameBlur_(e: Event) {
    await this.commitRename_(e.target as CrInputElement);
  }

  private async commitRename_(input: CrInputElement) {
    const key = this.renamingKey_;
    if (!key) {
      return;
    }
    this.renamingKey_ = '';
    const name = input.value.trim();
    if (name) {
      await this.proxy_.handler.renameProfile(key, name);
    }
  }

  protected onDeleteClick_(e: Event) {
    const key = (e.currentTarget as HTMLElement).dataset['key'];
    const profile = this.profiles_.find(p => p.pathKey === key);
    if (!profile) {
      return;
    }
    // Deleting a profile removes its data: always ask (Profiles.png card).
    this.pendingDelete_ = profile;
    this.shadowRoot?.querySelector<CrDialogElement>('#confirm')?.showModal();
  }

  protected onConfirmDeleteClick_() {
    const profile = this.pendingDelete_;
    this.closeConfirm_();
    if (profile) {
      this.proxy_.handler.deleteProfile(profile.pathKey);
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

  protected onShowPickerChange_(e: CustomEvent<boolean>) {
    this.proxy_.handler.setShowPickerOnStartup(e.detail);
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'profiles-app': ProfilesAppElement;
  }
}

customElements.define(ProfilesAppElement.is, ProfilesAppElement);
