// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {SpeedReportAppElement} from './speed_report_app.js';

export function getHtml(this: SpeedReportAppElement) {
  // clang-format off
  return html`<!--_html_template_start_-->
<main>
  <header>
    <div>
      <h1>${this.i18n_('title')}</h1>
      <p class="note">${this.i18n_('localNote')}</p>
    </div>
    <div class="actions">
      <cr-button class="text" @click="${this.onRefreshClick_}">
        ${this.i18n_('refresh')}
      </cr-button>
      <cr-button class="text" @click="${this.onCopyClick_}"
          ?disabled="${!this.report_}">
        ${this.copied_ ? this.i18n_('copied') : this.i18n_('copyReport')}
      </cr-button>
    </div>
  </header>

  ${this.report_ ? html`
  <section aria-labelledby="startupTitle">
    <h2 id="startupTitle">${this.i18n_('startupTitle')}</h2>
    <div class="row">
      <span class="label">${this.i18n_('startupWindow')}</span>
      <span class="value">
        ${this.timing_(this.report_.startup.windowFirstPaint)}
      </span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('startupFirstPage')}</span>
      <span class="value">
        ${this.timing_(this.report_.startup.firstPagePaint)}
      </span>
    </div>
    <div class="row">
      <div class="label two-line">
        <span>${this.i18n_('startupHistory')}</span>
        <span class="host">${this.startupSummary_()}</span>
      </div>
      <div class="startup-bars" role="img"
          aria-label="${this.startupSummary_()}">
        ${this.startupBars_().map((sample, index, bars) => html`
          <span class="startup-bar" ?latest="${index === bars.length - 1}"
              title="${this.startupBarLabel_(sample)}"
              style="height: ${this.startupBarHeight_(sample)}px"></span>
        `)}
      </div>
      ${this.startupBars_().length > 0 ? html`
        <cr-button class="text" @click="${this.onClearStartupClick_}">
          ${this.i18n_('startupClear')}
        </cr-button>
      ` : ''}
    </div>
  </section>

  <section aria-labelledby="pageLoadsTitle">
    <h2 id="pageLoadsTitle">${this.i18n_('pageLoadsTitle')}
      <span class="dim">
        ${this.i18nf_('pageLoadsCount', this.report_.pageLoads.count)}
      </span>
    </h2>
    <div class="row">
      <span class="label">${this.i18n_('pageLoadsFcp')}</span>
      <span class="value">
        ${this.timing_(this.report_.pageLoads.firstContentfulPaint)}
      </span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('pageLoadsLcp')}</span>
      <span class="value">
        ${this.timing_(this.report_.pageLoads.largestContentfulPaint)}
      </span>
    </div>
  </section>

  <section aria-labelledby="memoryTitle">
    <h2 id="memoryTitle">${this.i18n_('memoryTitle')}
      <span class="dim">
        ${this.i18nf_('memoryAwakeTabs', this.report_.memory.awakeTabCount,
                      this.bytes_(this.report_.memory.awakeBytes))}
      </span>
    </h2>
    ${this.report_.memory.topTabs.length === 0 ? html`
      <div class="row dim">${this.i18n_('memoryMeasuring')}</div>
    ` : ''}
    ${this.report_.memory.topTabs.map(tab => html`
      <div class="row">
        <span class="label two-line">
          <span class="title">${tab.title || tab.host}</span>
          <span class="host">${tab.host}</span>
        </span>
        <span class="value">${this.bytes_(tab.bytes)}</span>
      </div>
    `)}
  </section>

  <section aria-labelledby="processesTitle">
    <h2 id="processesTitle">${this.i18n_('processesTitle')}</h2>
    <div class="row">
      <span class="label">${this.i18n_('processBrowser')}</span>
      <span class="value">
        ${this.processBytes_(this.report_.memory.browserBytes)}
      </span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('processGpu')}</span>
      <span class="value">
        ${this.processBytes_(this.report_.memory.gpuBytes)}
      </span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('processHelpers')}</span>
      <span class="value">
        ${this.processBytes_(this.report_.memory.helpersBytes)}
      </span>
    </div>
  </section>

  <section aria-labelledby="sleepingTitle">
    <h2 id="sleepingTitle">${this.i18n_('sleepingTitle')}
      <span class="dim">
        ${this.i18nf_('sleepingFreed',
                      this.bytes_(this.report_.sleeping.freedBytes))}
      </span>
    </h2>
    ${!this.report_.sleeping.memorySaverOn ? html`
      <div class="row dim">
        <span class="label">${this.i18n_('sleepingOff')}</span>
        <cr-button class="text" @click="${this.onSettingsClick_}">
          ${this.i18n_('settingsLink')}
        </cr-button>
      </div>
    ` : ''}
    ${this.report_.sleeping.tabs.length === 0 ? html`
      <div class="row dim">${this.i18n_('sleepingNone')}</div>
    ` : ''}
    ${this.report_.sleeping.tabs.map(tab => html`
      <div class="row">
        <!-- Lucide "moon" (ISC): 24 px canvas, stroke 1.5, shown at 16 px -->
        <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
          <path d="M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z"></path>
        </svg>
        <span class="label two-line">
          <span class="title">${tab.title || tab.host}</span>
          <span class="host">${tab.host}</span>
        </span>
        <span class="value">
          ${tab.bytes > 0 ? this.bytes_(tab.bytes) : ''}
        </span>
        ${tab.canKeepAwake ? html`
          <cr-button class="text" data-host="${tab.host}"
              data-awake="${tab.keptAwake}"
              @click="${this.onKeepAwakeClick_}">
            ${tab.keptAwake ? this.i18n_('letSleep') : this.i18n_('keepAwake')}
          </cr-button>
        ` : ''}
      </div>
    `)}
    ${this.report_.sleeping.keptAwakeSites.length > 0 ? html`
      <h3>${this.i18n_('keptAwakeTitle')}</h3>
    ` : ''}
    ${this.report_.sleeping.keptAwakeSites.map(host => html`
      <div class="row">
        <span class="label">${host}</span>
        <cr-button class="text" data-host="${host}" data-awake="true"
            @click="${this.onKeepAwakeClick_}">
          ${this.i18n_('letSleep')}
        </cr-button>
      </div>
    `)}
  </section>

  <section aria-labelledby="adblockTitle">
    <h2 id="adblockTitle">${this.i18n_('adblockTitle')}</h2>
    ${this.report_.adblock.available ? html`
      <div class="row">
        <span class="label">${this.i18n_('adblockWeek')}</span>
        <span class="value">${this.report_.adblock.week}</span>
      </div>
      <div class="row">
        <span class="label">${this.i18n_('adblockAds')}</span>
        <span class="value">${this.report_.adblock.ads}</span>
      </div>
      <div class="row">
        <span class="label">${this.i18n_('adblockTrackers')}</span>
        <span class="value">${this.report_.adblock.trackers}</span>
      </div>
      <div class="row">
        <span class="label">${this.i18n_('adblockCookies')}</span>
        <span class="value">${this.report_.adblock.cookieNotices}</span>
      </div>
    ` : html`
      <div class="row dim">${this.i18n_('adblockUnavailable')}</div>
    `}
  </section>

  <section aria-labelledby="settingsTitle">
    <h2 id="settingsTitle">${this.i18n_('settingsTitle')}</h2>
    <div class="row">
      <span class="label">${this.i18n_('memorySaver')}</span>
      <span class="value">${this.memorySaverText_()}</span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('energySaver')}</span>
      <span class="value">${this.energySaverText_()}</span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('preload')}</span>
      <span class="value">${this.preloadText_()}</span>
    </div>
    <div class="row">
      <span class="label">${this.i18n_('keptAwakeCount')}</span>
      <span class="value">${this.report_.settings.keptAwakeCount}</span>
    </div>
    ${this.report_.settings.managed ? html`
      <div class="row dim">${this.i18n_('settingsManaged')}</div>
    ` : ''}
  </section>

  <footer>
    <cr-button class="text" @click="${this.onSettingsClick_}">
      ${this.i18n_('settingsLink')}
    </cr-button>
  </footer>
  ` : ''}
</main>
<!--_html_template_end_-->`;
  // clang-format on
}
