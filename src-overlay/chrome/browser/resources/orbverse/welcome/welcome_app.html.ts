// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import {ColorScheme, ImportItemState} from './welcome.mojom-webui.js';
import {Step} from './welcome_app.js';
import type {WelcomeAppElement} from './welcome_app.js';
import {icon, logo} from './welcome_icons.js';

export function getHtml(this: WelcomeAppElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<div class="page">
  <div class="dots" role="img" aria-label="${this.stepLabel_()}">
    ${this.dots_().map(index => html`
      <span class="${this.dotClass_(index)}"></span>`)}
  </div>

  ${this.isStep_(Step.HELLO) ? html`
    <main class="${this.stepClass_()} centred hello">
      ${logo()}
      <h1 class="hello-title rise rise-title" tabindex="-1">
        ${this.i18n_('title')}
      </h1>
      <p class="tagline rise rise-tagline">${this.i18n_('tagline')}</p>
      <div class="hello-buttons rise rise-buttons">
        <button class="primary wide" @click="${this.onGetStartedClick_}">
          ${this.i18n_('getStarted')}
        </button>
        <button class="ghost" @click="${this.onSkipSetupClick_}">
          ${this.i18n_('skipSetup')}
        </button>
      </div>
      <p class="small-print rise rise-print">${this.i18n_('smallPrint')}</p>
    </main>` : ''}

  ${this.isStep_(Step.IMPORT) ? html`
    <main class="${this.stepClass_()}">
      <div class="heading">
        <h1 tabindex="-1">${this.i18n_('importTitle')}</h1>
        <p class="dim">${this.i18n_('importSubtitle')}</p>
      </div>

      ${this.noSources_() ? html`
        <p>${this.i18n_('importNone')}</p>
        <p class="dim note">${this.i18n_('importNote')}</p>` : ''}

      ${this.hasSources_() && this.isPicking_() ? html`
        <section class="group" aria-labelledby="foundHeading">
          <h2 id="foundHeading">${this.i18n_('importFound')}</h2>
          <div class="sources" role="radiogroup" aria-labelledby="foundHeading"
              @keydown="${this.onSourceKeydown_}">
            ${this.sourceList_().map(source => html`
              <button class="source-row" role="radio"
                  aria-checked="${this.isSelected_(source)}"
                  tabindex="${this.sourceTabIndex_(source)}"
                  data-id="${source.id}" @click="${this.onSourceClick_}">
                <span class="initial" aria-hidden="true">
                  ${this.initial_(source)}
                </span>
                <span class="text">
                  <span>${source.browserName}</span>
                  <span class="dim">${this.profileLine_(source)}</span>
                </span>
                <span class="radio" aria-hidden="true">
                  <span class="radio-dot"></span>
                </span>
              </button>`)}
          </div>
        </section>
        <section class="group" aria-labelledby="whatHeading">
          <h2 id="whatHeading">${this.i18n_('importWhat')}</h2>
          <div class="items">
            ${this.offeredItems_().map(item => html`
              <button class="item-row" role="checkbox"
                  aria-checked="${this.isChecked_(item)}"
                  data-item="${item}" @click="${this.onItemClick_}">
                <span class="checkbox" aria-hidden="true">
                  ${this.isChecked_(item) ? html`
                    <span class="pop tick">${icon('check', 12)}</span>` : ''}
                </span>
                <span>${this.itemLabel_(item)}</span>
              </button>`)}
          </div>
        </section>
        <p class="dim note">${this.i18n_('importNote')}</p>` : ''}

      ${this.hasSources_() && !this.isPicking_() ? html`
        <section class="group" aria-live="polite">
          <div class="import-head">
            <span class="initial" aria-hidden="true">
              ${this.importInitial_()}
            </span>
            <span class="text">
              <span>${this.importHeading_()}</span>
              <span class="dim">${this.importSubheading_()}</span>
            </span>
          </div>
          <div class="progress" aria-hidden="true">
            <div class="progress-bar" style="width: ${this.progressWidth_()}">
            </div>
          </div>
          ${this.importItems_.map(item => html`
            <div class="progress-row">
              <span class="grow">${this.itemLabel_(item.item)}</span>
              <span class="dim">${this.itemStatus_(item)}</span>
              ${this.isItemState_(item, ImportItemState.kDone) ? html`
                <span class="pop accent">${icon('circle-check', 16)}</span>
              ` : ''}
              ${this.isItemState_(item, ImportItemState.kRunning) ? html`
                <span class="dim">${icon('loader-circle', 16, 'spin')}</span>
              ` : ''}
              ${this.isItemState_(item, ImportItemState.kWaiting) ? html`
                <span class="off">${icon('circle', 16)}</span>
              ` : ''}
              ${this.isItemState_(item, ImportItemState.kSourceLocked) ? html`
                <button class="pill" @click="${this.onRetryClick_}">
                  ${this.i18n_('importRetry')}
                </button>` : ''}
              ${this.isItemState_(item, ImportItemState.kPasswordsLocked) ?
                  html`
                <button class="pill" @click="${this.onPasswordFileClick_}">
                  ${this.i18n_('importPasswordsFile')}
                </button>` : ''}
            </div>`)}
          ${this.showPasswordsHelp_() ? html`
            <p class="dim note">${this.passwordsHelp_()}</p>` : ''}
        </section>` : ''}
    </main>` : ''}

  ${this.isStep_(Step.LOOK) ? html`
    <main class="${this.stepClass_()}">
      <div class="heading">
        <h1 tabindex="-1">${this.i18n_('lookTitle')}</h1>
        <p class="dim">${this.i18n_('lookSubtitle')}</p>
      </div>
      <div class="stage" aria-hidden="true">
        <div class="mini">
          <div class="mini-tabs">
            <span class="mini-tab current">
              <span class="mini-ring"></span><span class="mini-line ink"></span>
            </span>
            <span class="mini-tab">
              <span class="mini-fav"></span><span class="mini-line"></span>
            </span>
            <span class="grow"></span>
            <span class="mini-min"></span>
            <span class="mini-max"></span>
            <span class="mini-close"></span>
          </div>
          <div class="mini-bar"><span class="mini-url"></span></div>
          <div class="mini-ntp">
            <span class="mini-title"></span>
            <span class="mini-search"></span>
            <span class="mini-tiles">
              <span></span><span></span><span></span><span></span><span></span>
            </span>
          </div>
        </div>
      </div>
      <div class="pick-row">
        <div class="text">
          <span id="modeLabel">${this.i18n_('lookMode')}</span>
          ${this.isMode_(ColorScheme.kSystem) ? html`
            <span class="dim">${this.i18n_('modeFollows')}</span>` : ''}
        </div>
        <div class="segmented" role="group" aria-labelledby="modeLabel">
          ${this.modes_().map(mode => html`
            <button class="segment" aria-pressed="${this.isMode_(mode)}"
                data-mode="${mode}" @click="${this.onModeClick_}">
              ${this.modeLabel_(mode)}
            </button>`)}
        </div>
      </div>
      <div class="pick-row">
        <div class="text">
          <span id="hueLabel">${this.i18n_('lookColour')}</span>
          <span class="dim">${this.currentHueName_()}</span>
        </div>
        <div class="hues" role="group" aria-labelledby="hueLabel">
          ${this.hues_().map(index => html`
            <button class="hue" aria-label="${this.hueName_(index)}"
                title="${this.hueName_(index)}"
                aria-pressed="${this.isHue_(index)}" data-hue="${index}"
                @click="${this.onHueClick_}">
              <span class="${this.hueClass_(index)}"></span>
            </button>`)}
        </div>
      </div>
      <p class="dim note">${this.i18n_('lookNote')}</p>
    </main>` : ''}

  ${this.isStep_(Step.PRIVACY) ? html`
    <main class="${this.stepClass_()} tight">
      <div class="heading">
        <h1 tabindex="-1">${this.i18n_('privateTitle')}</h1>
        <p class="dim">${this.i18n_('privateSubtitle')}</p>
      </div>
      <div class="rows">
        ${this.privacyRows_.map(row => html`
          <div class="row">
            <span class="row-icon">${icon(this.rowIcon_(row), 18)}</span>
            <span class="text">
              <span id="${this.rowLabelId_(row)}">${this.rowLabel_(row)}</span>
              <span class="dim">${this.rowSublabel_(row)}</span>
            </span>
            <button class="switch" role="switch"
                aria-checked="${row.enabled}"
                aria-labelledby="${this.rowLabelId_(row)}"
                ?disabled="${row.managed}" data-setting="${row.setting}"
                @click="${this.onPrivacyClick_}">
              <span class="knob"></span>
            </button>
          </div>`)}
      </div>
      <p class="dim note">${this.i18n_('privateNote')}</p>
    </main>` : ''}

  ${this.isStep_(Step.DEFAULT) ? html`
    <main class="${this.stepClass_()} tight">
      <div class="heading">
        <h1 tabindex="-1">${this.i18n_('defaultTitle')}</h1>
        <p class="dim">${this.i18n_('defaultSubtitle')}</p>
      </div>
      <div class="rows">
        ${this.canBeDefault_ ? html`
          <div class="row">
            <span class="row-icon">${icon('globe', 18)}</span>
            <span class="text">
              <span>${this.i18n_('defaultBrowser')}</span>
              <span class="dim" aria-live="polite">
                ${this.defaultSublabel_()}
              </span>
            </span>
            ${this.isDefault_ ? html`
              <span class="done pop" role="status">
                <span class="accent">${icon('circle-check', 16)}</span>
                ${this.i18n_('isDefault')}
              </span>` : html`
              <button class="pill" @click="${this.onMakeDefaultClick_}"
                  aria-disabled="${this.settingsOpened_}">
                ${this.i18n_('makeDefault')}
              </button>`}
          </div>` : ''}
        ${this.showPinRow_() ? html`
          <div class="row">
            <span class="row-icon">${icon('pin', 18)}</span>
            <span class="text">
              <span>${this.i18n_('pin')}</span>
              <span class="dim" aria-live="polite">${this.pinSublabel_()}</span>
            </span>
            ${this.pinned_ ? html`
              <span class="done pop" role="status">
                <span class="accent">${icon('circle-check', 16)}</span>
                ${this.i18n_('pinned')}
              </span>` : html`
              <button class="pill" @click="${this.onPinClick_}"
                  aria-disabled="${this.pinPending_}">
                ${this.i18n_('pinButton')}
              </button>`}
          </div>` : ''}
      </div>
      <p class="dim note">${this.defaultNote_()}</p>
    </main>` : ''}

  ${this.isStep_(Step.DONE) ? html`
    <main class="${this.stepClass_()} centred">
      <span class="done-mark pop" aria-hidden="true">${icon('check', 22)}</span>
      <h1 class="done-title" tabindex="-1">${this.i18n_('doneTitle')}</h1>
      <p class="tagline">${this.i18n_('doneSubtitle')}</p>
      <ul class="chips" aria-label="${this.i18n_('shortcuts')}">
        ${this.shortcuts_.map((shortcut, index) => html`
          <li class="${this.shortcutClass_(index)}">
            <span class="grow">${this.shortcutLabel_(shortcut)}</span>
            <span class="keys">
              ${this.shortcutKeys_(shortcut).map(key => html`
                <kbd>${key}</kbd>`)}
            </span>
          </li>`)}
      </ul>
      <div class="done-buttons">
        <button class="ghost" @click="${this.onBackClick_}">
          ${this.i18n_('back')}
        </button>
        <button class="primary wide" @click="${this.onStartBrowsingClick_}">
          ${this.i18n_('startBrowsing')}
        </button>
      </div>
    </main>` : ''}

  ${this.showFooter_() ? html`
    <footer>
      <button class="ghost back" @click="${this.onBackClick_}">
        ${icon('chevron-left', 16)}${this.i18n_('back')}
      </button>
      <span class="grow"></span>
      ${this.showSkip_() ? html`
        <button class="ghost" @click="${this.onSkipClick_}">
          ${this.i18n_('skip')}
        </button>` : ''}
      <button class="primary" ?disabled="${this.primaryDisabled_()}"
          @click="${this.onPrimaryClick_}">
        ${this.primaryLabel_()}
      </button>
    </footer>` : ''}

  ${this.toast_ ? html`
    <div class="toast pop" role="status">${this.toast_}</div>` : ''}
</div>
<!--_html_template_end_-->`;
  // clang-format on
}
