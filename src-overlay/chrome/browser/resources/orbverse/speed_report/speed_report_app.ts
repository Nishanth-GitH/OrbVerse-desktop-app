// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// chrome://speed-report (docs/SPEED-PLAN.md 8): startup time, page loads,
// tab memory, sleeping tabs and what the ad blocker stopped, from data that
// is already on this PC. Nothing is uploaded; "Copy report" puts plain text
// on the clipboard for the user to paste where they choose.

import '/strings.m.js';
import 'chrome://resources/cr_elements/cr_button/cr_button.js';

import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import type {SpeedReport, SpeedReportBrowserProxy} from './browser_proxy.js';
import {SpeedReportBrowserProxyImpl} from './browser_proxy.js';
import {getCss} from './speed_report_app.css.js';
import {getHtml} from './speed_report_app.html.js';

// The page asks for fresh tab memory numbers, then reads the report again
// after this delay (the measurement is asynchronous).
const MEMORY_REFRESH_DELAY_MS = 1500;
// While the page is visible it refreshes itself this often.
const AUTO_REFRESH_MS = 10000;

export function formatBytes(bytes: number): string {
  const mib = bytes / (1024 * 1024);
  if (mib >= 1024) {
    return `${(mib / 1024).toFixed(1)} GB`;
  }
  return `${Math.max(1, Math.round(mib))} MB`;
}

export function formatMs(ms: number): string {
  if (ms >= 1000) {
    return `${(ms / 1000).toFixed(1)} s`;
  }
  return `${Math.round(ms)} ms`;
}

export class SpeedReportAppElement extends CrLitElement {
  static get is() {
    return 'speed-report-app';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      report_: {type: Object},
      copied_: {type: Boolean},
    };
  }

  protected accessor report_: SpeedReport|null = null;
  protected accessor copied_: boolean = false;

  private proxy_: SpeedReportBrowserProxy =
      SpeedReportBrowserProxyImpl.getInstance();
  private timer_: number|null = null;
  private onVisibilityChange_ = () => this.handleVisibilityChange_();

  override connectedCallback() {
    super.connectedCallback();
    document.addEventListener('visibilitychange', this.onVisibilityChange_);
    this.refresh_(/*measureMemory=*/ true);
    this.startTimer_();
  }

  override disconnectedCallback() {
    super.disconnectedCallback();
    document.removeEventListener('visibilitychange', this.onVisibilityChange_);
    this.stopTimer_();
  }

  private handleVisibilityChange_() {
    if (document.hidden) {
      this.stopTimer_();
    } else {
      this.refresh_(/*measureMemory=*/ true);
      this.startTimer_();
    }
  }

  private startTimer_() {
    this.stopTimer_();
    this.timer_ = setInterval(() => this.refresh_(false), AUTO_REFRESH_MS);
  }

  private stopTimer_() {
    if (this.timer_ !== null) {
      clearInterval(this.timer_);
      this.timer_ = null;
    }
  }

  private async refresh_(measureMemory: boolean) {
    this.report_ = await this.proxy_.getSpeedReport();
    if (measureMemory) {
      this.proxy_.refreshTabMemory();
      setTimeout(async () => {
        this.report_ = await this.proxy_.getSpeedReport();
      }, MEMORY_REFRESH_DELAY_MS);
    }
  }

  protected i18n_(id: string): string {
    return loadTimeData.getString(id);
  }

  protected i18nf_(id: string, ...args: Array<string|number>): string {
    return loadTimeData.getStringF(id, ...args);
  }

  protected msOrDash_(ms: number|null): string {
    return ms === null ? this.i18n_('notMeasured') : formatMs(ms);
  }

  protected bytes_(bytes: number): string {
    return formatBytes(bytes);
  }

  protected onRefreshClick_() {
    this.refresh_(/*measureMemory=*/ true);
  }

  protected onSettingsClick_() {
    window.open('chrome://settings/performance');
  }

  protected onKeepAwakeClick_(e: Event) {
    const target = e.currentTarget as HTMLElement;
    const host = target.dataset['host'] || '';
    const keepAwake = target.dataset['awake'] !== 'true';
    if (!host) {
      return;
    }
    this.proxy_.setKeepAwake(host, keepAwake).then(
        () => this.refresh_(/*measureMemory=*/ false));
  }

  protected async onCopyClick_() {
    await navigator.clipboard.writeText(this.reportText_());
    this.copied_ = true;
    setTimeout(() => {
      this.copied_ = false;
    }, 2000);
  }

  // Plain text version of what is on screen (no page titles, only hosts).
  private reportText_(): string {
    const r = this.report_;
    if (!r) {
      return '';
    }
    const lines: string[] = [this.i18n_('title'), ''];
    lines.push(`${this.i18n_('startupTitle')}`);
    lines.push(`  ${this.i18n_('startupWindow')}: ${
        this.msOrDash_(r.startup.windowFirstPaintMs)}`);
    lines.push(`  ${this.i18n_('startupFirstPage')}: ${
        this.msOrDash_(r.startup.firstPageNonEmptyPaintMs)}`);
    lines.push(`${this.i18n_('pageLoadsTitle')} (${
        this.i18nf_('pageLoadsCount', r.pageLoads.count)})`);
    lines.push(`  ${this.i18n_('pageLoadsFcp')}: ${
        this.msOrDash_(r.pageLoads.fcpMeanMs)}`);
    lines.push(`  ${this.i18n_('pageLoadsLcp')}: ${
        this.msOrDash_(r.pageLoads.lcpMeanMs)}`);
    lines.push(`${this.i18n_('memoryTitle')}: ${
        this.i18nf_(
            'memoryAwakeTabs', r.memory.awakeTabCount,
            formatBytes(r.memory.awakeBytes))}`);
    for (const tab of r.memory.topTabs) {
      lines.push(`  ${tab.host || '-'}: ${formatBytes(tab.bytes)}`);
    }
    lines.push(`${this.i18n_('sleepingTitle')}: ${r.sleeping.count}, ${
        this.i18nf_('sleepingFreed', formatBytes(r.sleeping.freedBytes))}`);
    if (r.adblock.available) {
      lines.push(`${this.i18n_('adblockTitle')}, ${
          this.i18n_('adblockWeek')}: ${r.adblock.week || 0}`);
    }
    return lines.join('\n') + '\n';
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'speed-report-app': SpeedReportAppElement;
  }
}

customElements.define(SpeedReportAppElement.is, SpeedReportAppElement);
