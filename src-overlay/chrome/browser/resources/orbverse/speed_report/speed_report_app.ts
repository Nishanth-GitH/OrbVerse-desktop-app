// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// chrome://speed-report (docs/SPEED-PLAN.md 8): startup time, page loads,
// tab and process memory, sleeping tabs, what the ad blocker stopped and the
// settings that affect speed, from data that is already on this PC. Nothing
// is uploaded; "Copy report" puts plain text on the clipboard for the user
// to paste where they choose.

import '/strings.m.js';
import 'chrome://resources/cr_elements/cr_button/cr_button.js';

import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {SpeedReportBrowserProxy} from './browser_proxy.js';
import {getCss} from './speed_report_app.css.js';
import {getHtml} from './speed_report_app.html.js';
import {EnergySaver, MemorySaverTiming, Preload} from './speed_report.mojom-webui.js';
import type {Report, StartupSample, Timing} from './speed_report.mojom-webui.js';

// The page asks for fresh memory numbers, then reads the report again after
// this delay (the measurement is asynchronous).
const MEMORY_REFRESH_DELAY_MS = 1500;
// While the page is visible it refreshes itself this often.
const AUTO_REFRESH_MS = 10000;
// How long the "Copied" label stays on the copy button.
const COPIED_MS = 2000;
// Launches shown in the Startup card's chart (extras/0047).
const STARTUP_BARS = 10;
// Height of the tallest bar, in px.
const STARTUP_BAR_MAX_PX = 28;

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

  protected accessor report_: Report|null = null;
  protected accessor copied_: boolean = false;

  private proxy_: SpeedReportBrowserProxy =
      SpeedReportBrowserProxy.getInstance();
  private timer_: number|null = null;
  private onVisibilityChange_ = () => this.handleVisibilityChange_();

  override connectedCallback() {
    super.connectedCallback();
    document.addEventListener('visibilitychange', this.onVisibilityChange_);
    void this.refresh_(/*measureMemory=*/ true);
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
      void this.refresh_(/*measureMemory=*/ true);
      this.startTimer_();
    }
  }

  private startTimer_() {
    this.stopTimer_();
    this.timer_ = setInterval(() => {
      void this.refresh_(/*measureMemory=*/ false);
    }, AUTO_REFRESH_MS);
  }

  private stopTimer_() {
    if (this.timer_ !== null) {
      clearInterval(this.timer_);
      this.timer_ = null;
    }
  }

  private async refresh_(measureMemory: boolean) {
    this.report_ = (await this.proxy_.handler.getReport()).report;
    if (measureMemory) {
      this.proxy_.handler.refreshMemory();
      setTimeout(() => {
        void this.refresh_(/*measureMemory=*/ false);
      }, MEMORY_REFRESH_DELAY_MS);
    }
  }

  protected i18n_(id: string): string {
    return loadTimeData.getString(id);
  }

  protected i18nf_(id: string, ...args: Array<string|number>): string {
    return loadTimeData.getStringF(id, ...args);
  }

  protected timing_(timing: Timing): string {
    return timing.measured ? formatMs(timing.ms) : this.i18n_('notMeasured');
  }

  // The last STARTUP_BARS launches, oldest first.
  protected startupBars_(): StartupSample[] {
    const history = this.report_?.startup.history || [];
    return history.slice(-STARTUP_BARS);
  }

  protected startupBarHeight_(sample: StartupSample): number {
    const bars = this.startupBars_();
    const slowest = Math.max(...bars.map(s => s.windowMs), 1);
    return Math.max(2, Math.round(
        sample.windowMs / slowest * STARTUP_BAR_MAX_PX));
  }

  protected startupBarLabel_(sample: StartupSample): string {
    return `${new Date(sample.time * 1000).toLocaleString()}: ${
        formatMs(sample.windowMs)}`;
  }

  // "Median 640 ms · fastest 410 ms" over the bars shown.
  protected startupSummary_(): string {
    const values = this.startupBars_().map(s => s.windowMs).sort(
        (a, b) => a - b);
    if (values.length === 0) {
      return this.i18n_('startupNoHistory');
    }
    const middle = Math.floor(values.length / 2);
    const median = values.length % 2 ?
        values[middle]! :
        (values[middle - 1]! + values[middle]!) / 2;
    return this.i18nf_(
        'startupMedian', formatMs(median), formatMs(values[0]!));
  }

  protected async onClearStartupClick_() {
    await this.proxy_.handler.clearStartupHistory();
    await this.refresh_(/*measureMemory=*/ false);
  }

  protected bytes_(bytes: number): string {
    return formatBytes(bytes);
  }

  // Process memory is 0 until the performance manager measured it once.
  protected processBytes_(bytes: number): string {
    return bytes > 0 ? formatBytes(bytes) : this.i18n_('memoryMeasuring');
  }

  protected memorySaverText_(): string {
    switch (this.report_?.settings.memorySaver) {
      case MemorySaverTiming.kLater:
        return this.i18n_('memorySaverLater');
      case MemorySaverTiming.kBalanced:
        return this.i18n_('memorySaverBalanced');
      case MemorySaverTiming.kSooner:
        return this.i18n_('memorySaverSooner');
      default:
        return this.i18n_('valueOff');
    }
  }

  protected energySaverText_(): string {
    switch (this.report_?.settings.energySaver) {
      case EnergySaver.kBatteryLow:
        return this.i18n_('energySaverBatteryLow');
      case EnergySaver.kUnplugged:
        return this.i18n_('energySaverUnplugged');
      case EnergySaver.kAlways:
        return this.i18n_('energySaverAlways');
      default:
        return this.i18n_('valueOff');
    }
  }

  protected preloadText_(): string {
    switch (this.report_?.settings.preload) {
      case Preload.kStandard:
        return this.i18n_('preloadStandard');
      case Preload.kExtended:
        return this.i18n_('preloadExtended');
      default:
        return this.i18n_('valueOff');
    }
  }

  protected onRefreshClick_() {
    void this.refresh_(/*measureMemory=*/ true);
  }

  protected onSettingsClick_() {
    window.open('chrome://settings/performance');
  }

  protected async onKeepAwakeClick_(e: Event) {
    const target = e.currentTarget as HTMLElement;
    const host = target.dataset['host'] || '';
    const keepAwake = target.dataset['awake'] !== 'true';
    if (!host) {
      return;
    }
    await this.proxy_.handler.setKeepAwake(host, keepAwake);
    await this.refresh_(/*measureMemory=*/ false);
  }

  protected async onCopyClick_() {
    await navigator.clipboard.writeText(this.reportText_());
    this.copied_ = true;
    setTimeout(() => {
      this.copied_ = false;
    }, COPIED_MS);
  }

  // Plain text version of what is on screen (no page titles, only hosts).
  private reportText_(): string {
    const r = this.report_;
    if (!r) {
      return '';
    }
    const lines: string[] = [this.i18n_('title'), ''];
    lines.push(this.i18n_('startupTitle'));
    lines.push(`  ${this.i18n_('startupWindow')}: ${
        this.timing_(r.startup.windowFirstPaint)}`);
    lines.push(`  ${this.i18n_('startupFirstPage')}: ${
        this.timing_(r.startup.firstPagePaint)}`);
    if (r.startup.history.length > 0) {
      lines.push(`  ${this.i18n_('startupHistory')}: ${
          this.startupSummary_()}`);
      for (const sample of r.startup.history) {
        lines.push(`    ${new Date(sample.time * 1000).toISOString()}  ${
            formatMs(sample.windowMs)} / ${
            this.timing_(sample.firstPagePaint)}`);
      }
    }
    lines.push(`${this.i18n_('pageLoadsTitle')} (${
        this.i18nf_('pageLoadsCount', r.pageLoads.count)})`);
    lines.push(`  ${this.i18n_('pageLoadsFcp')}: ${
        this.timing_(r.pageLoads.firstContentfulPaint)}`);
    lines.push(`  ${this.i18n_('pageLoadsLcp')}: ${
        this.timing_(r.pageLoads.largestContentfulPaint)}`);
    lines.push(`${this.i18n_('memoryTitle')}: ${
        this.i18nf_(
            'memoryAwakeTabs', r.memory.awakeTabCount,
            formatBytes(r.memory.awakeBytes))}`);
    for (const tab of r.memory.topTabs) {
      lines.push(`  ${tab.host || '-'}: ${formatBytes(tab.bytes)}`);
    }
    lines.push(this.i18n_('processesTitle'));
    lines.push(`  ${this.i18n_('processBrowser')}: ${
        this.processBytes_(r.memory.browserBytes)}`);
    lines.push(`  ${this.i18n_('processGpu')}: ${
        this.processBytes_(r.memory.gpuBytes)}`);
    lines.push(`  ${this.i18n_('processHelpers')}: ${
        this.processBytes_(r.memory.helpersBytes)}`);
    lines.push(`${this.i18n_('sleepingTitle')}: ${r.sleeping.count}, ${
        this.i18nf_('sleepingFreed', formatBytes(r.sleeping.freedBytes))}`);
    if (r.adblock.available) {
      lines.push(`${this.i18n_('adblockTitle')}, ${
          this.i18n_('adblockWeek')}: ${r.adblock.week}`);
    }
    lines.push(this.i18n_('settingsTitle'));
    lines.push(`  ${this.i18n_('memorySaver')}: ${this.memorySaverText_()}`);
    lines.push(`  ${this.i18n_('energySaver')}: ${this.energySaverText_()}`);
    lines.push(`  ${this.i18n_('preload')}: ${this.preloadText_()}`);
    lines.push(`  ${this.i18n_('keptAwakeCount')}: ${
        r.settings.keptAwakeCount}`);
    return lines.join('\n') + '\n';
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'speed-report-app': SpeedReportAppElement;
  }
}

customElements.define(SpeedReportAppElement.is, SpeedReportAppElement);
