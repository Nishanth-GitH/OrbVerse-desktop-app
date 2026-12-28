// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

import type {TabRow} from './browser_proxy.js';
import type {SpeedReportAppElement} from './speed_report_app.js';

// Lucide "moon" (ISC): 24 px canvas, stroke 1.5, shown at 16 px.
function moonIcon() {
  return html`<svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
    <path d="M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z"></path>
  </svg>`;
}

function metricRow(label: string, value: string) {
  return html`<div class="row">
    <span class="label">${label}</span>
    <span class="value">${value}</span>
  </div>`;
}

export function getHtml(this: SpeedReportAppElement) {
  const r = this.report_;
  // clang-format off
  return html`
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
      <cr-button class="text" @click="${this.onCopyClick_}" ?disabled="${!r}">
        ${this.copied_ ? this.i18n_('copied') : this.i18n_('copyReport')}
      </cr-button>
    </div>
  </header>

  ${r ? html`
  <section aria-labelledby="startupTitle">
    <h2 id="startupTitle">${this.i18n_('startupTitle')}</h2>
    ${metricRow(this.i18n_('startupWindow'),
                this.msOrDash_(r.startup.windowFirstPaintMs))}
    ${metricRow(this.i18n_('startupFirstPage'),
                this.msOrDash_(r.startup.firstPageNonEmptyPaintMs))}
  </section>

  <section aria-labelledby="pageLoadsTitle">
    <h2 id="pageLoadsTitle">${this.i18n_('pageLoadsTitle')}
      <span class="dim">
        ${this.i18nf_('pageLoadsCount', r.pageLoads.count)}
      </span>
    </h2>
    ${metricRow(this.i18n_('pageLoadsFcp'),
                this.msOrDash_(r.pageLoads.fcpMeanMs))}
    ${metricRow(this.i18n_('pageLoadsLcp'),
                this.msOrDash_(r.pageLoads.lcpMeanMs))}
  </section>

  <section aria-labelledby="memoryTitle">
    <h2 id="memoryTitle">${this.i18n_('memoryTitle')}
      <span class="dim">
        ${this.i18nf_('memoryAwakeTabs', r.memory.awakeTabCount,
                      this.bytes_(r.memory.awakeBytes))}
      </span>
    </h2>
    ${r.memory.topTabs.length === 0 ? html`
      <div class="row dim">${this.i18n_('memoryMeasuring')}</div>
    ` : r.memory.topTabs.map((tab: TabRow) => html`
      <div class="row">
        <span class="label two-line">
          <span class="title">${tab.title || tab.host}</span>
          <span class="host">${tab.host}</span>
        </span>
        <span class="value">${this.bytes_(tab.bytes)}</span>
      </div>
    `)}
  </section>

  <section aria-labelledby="sleepingTitle">
    <h2 id="sleepingTitle">${this.i18n_('sleepingTitle')}
      <span class="dim">
        ${this.i18nf_('sleepingFreed', this.bytes_(r.sleeping.freedBytes))}
      </span>
    </h2>
    ${!r.sleeping.memorySaverOn ? html`
      <div class="row dim">
        <span class="label">${this.i18n_('sleepingOff')}</span>
        <cr-button class="text" @click="${this.onSettingsClick_}">
          ${this.i18n_('settingsLink')}
        </cr-button>
      </div>
    ` : ''}
    ${r.sleeping.tabs.length === 0 ? html`
      <div class="row dim">${this.i18n_('sleepingNone')}</div>
    ` : r.sleeping.tabs.map((tab: TabRow) => html`
      <div class="row">
        ${moonIcon()}
        <span class="label two-line">
          <span class="title">${tab.title || tab.host}</span>
          <span class="host">${tab.host}</span>
        </span>
        <span class="value">${tab.bytes > 0 ? this.bytes_(tab.bytes) : ''}</span>
        ${tab.canKeepAwake ? html`
          <cr-button class="text" data-host="${tab.host}"
              data-awake="${!!tab.keptAwake}"
              @click="${this.onKeepAwakeClick_}">
            ${tab.keptAwake ? this.i18n_('letSleep') : this.i18n_('keepAwake')}
          </cr-button>
        ` : ''}
      </div>
    `)}
    ${r.sleeping.keptAwakeSites.length > 0 ? html`
      <h3>${this.i18n_('keptAwakeTitle')}</h3>
      ${r.sleeping.keptAwakeSites.map((host: string) => html`
        <div class="row">
          <span class="label">${host}</span>
          <cr-button class="text" data-host="${host}" data-awake="true"
              @click="${this.onKeepAwakeClick_}">
            ${this.i18n_('letSleep')}
          </cr-button>
        </div>
      `)}
    ` : ''}
  </section>

  <section aria-labelledby="adblockTitle">
    <h2 id="adblockTitle">${this.i18n_('adblockTitle')}</h2>
    ${r.adblock.available ? html`
      ${metricRow(this.i18n_('adblockWeek'), `${r.adblock.week || 0}`)}
      ${metricRow(this.i18n_('adblockAds'), `${r.adblock.ads || 0}`)}
      ${metricRow(this.i18n_('adblockTrackers'), `${r.adblock.trackers || 0}`)}
      ${metricRow(this.i18n_('adblockCookies'),
                  `${r.adblock.cookieNotices || 0}`)}
    ` : html`
      <div class="row dim">${this.i18n_('adblockUnavailable')}</div>
    `}
  </section>

  <footer>
    <cr-button class="text" @click="${this.onSettingsClick_}">
      ${this.i18n_('settingsLink')}
    </cr-button>
  </footer>
  ` : ''}
</main>`;
  // clang-format on
}
