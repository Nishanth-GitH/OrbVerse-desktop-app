// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// orbverse://adblock: Settings, Privacy, Ad blocker (design
// AdblockSettings.png), its "Your rules" subpage at /rules
// (AdblockRules.png), and orbverse://adblock-internals.
// docs/ADBLOCK-PLAN.md 4.5. English only, like the rest of the v1 UI.

import 'chrome://resources/cr_elements/cr_button/cr_button.js';
import 'chrome://resources/cr_elements/cr_icon_button/cr_icon_button.js';
import 'chrome://resources/cr_elements/cr_input/cr_input.js';
import 'chrome://resources/cr_elements/cr_toggle/cr_toggle.js';
import 'chrome://resources/cr_elements/icons.html.js';

import type {CrInputElement} from 'chrome://resources/cr_elements/cr_input/cr_input.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import {getCss} from './adblock_app.css.js';
import {getHtml} from './adblock_app.html.js';
import type {FilterList, Internals, State} from './adblock_settings.mojom-webui.js';
import {describeRule, formatAgo, formatCount, formatDate, GROUPS, ListGroup, View} from './adblock_util.js';
import type {GroupRow} from './adblock_util.js';
import {AdblockBrowserProxy} from './browser_proxy.js';

function splitLines(text: string): string[] {
  return text.split(/\r?\n/).map(l => l.trim()).filter(l => l.length > 0);
}

function download(fileName: string, text: string) {
  const url = URL.createObjectURL(new Blob([text], {type: 'text/plain'}));
  const a = document.createElement('a');
  a.href = url;
  a.download = fileName;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function pickTextFile(): Promise<string|null> {
  return new Promise(resolve => {
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.txt,text/plain';
    input.addEventListener('change', async () => {
      const file = input.files && input.files[0];
      if (!file || file.size > 4 * 1024 * 1024) {
        resolve(null);
        return;
      }
      resolve(await file.text());
    }, {once: true});
    input.addEventListener('cancel', () => resolve(null), {once: true});
    input.click();
  });
}

export class AdblockAppElement extends CrLitElement {
  static get is() {
    return 'adblock-app';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      view_: {type: String},
      state_: {type: Object},
      internals_: {type: Object},
      expandedGroup_: {type: Number},
      addingSite_: {type: Boolean},
      addingRule_: {type: Boolean},
      addingList_: {type: Boolean},
      siteError_: {type: String},
      listError_: {type: String},
      message_: {type: String},
    };
  }

  protected accessor view_: View = View.MAIN;
  protected accessor state_: State|null = null;
  protected accessor internals_: Internals|null = null;
  // Group whose individual lists are shown (-1 = none).
  protected accessor expandedGroup_: number = -1;
  protected accessor addingSite_: boolean = false;
  protected accessor addingRule_: boolean = false;
  protected accessor addingList_: boolean = false;
  protected accessor siteError_: string = '';
  protected accessor listError_: string = '';
  // Short confirmation under a section ("12 rules added").
  protected accessor message_: string = '';

  private proxy_: AdblockBrowserProxy = AdblockBrowserProxy.getInstance();
  private listenerId_: number|null = null;
  private onPopState_ = () => this.readLocation_();

  override connectedCallback() {
    super.connectedCallback();
    this.readLocation_();
    window.addEventListener('popstate', this.onPopState_);
    this.listenerId_ =
        this.proxy_.callbackRouter.onStateChanged.addListener(() => {
          this.refresh_();
        });
    this.refresh_();
  }

  override disconnectedCallback() {
    super.disconnectedCallback();
    window.removeEventListener('popstate', this.onPopState_);
    if (this.listenerId_ !== null) {
      this.proxy_.callbackRouter.removeListener(this.listenerId_);
      this.listenerId_ = null;
    }
  }

  private readLocation_() {
    if (location.host === 'adblock-internals') {
      this.view_ = View.INTERNALS;
    } else if (location.pathname.replace(/\/+$/, '') === '/rules') {
      this.view_ = View.RULES;
    } else {
      this.view_ = View.MAIN;
    }
    document.title =
        this.view_ === View.RULES ? 'Your rules' :
        this.view_ === View.INTERNALS ? 'Ad blocker internals' : 'Ad blocker';
  }

  private async refresh_() {
    const {state} = await this.proxy_.handler.getState();
    this.state_ = state;
    if (this.view_ === View.INTERNALS) {
      const {internals} = await this.proxy_.handler.getInternals();
      this.internals_ = internals;
    }
  }

  // --- Navigation ---------------------------------------------------------

  protected onOpenRulesClick_() {
    history.pushState({}, '', '/rules');
    this.readLocation_();
    this.message_ = '';
    window.scrollTo(0, 0);
  }

  protected onBackClick_() {
    if (this.view_ === View.RULES) {
      history.pushState({}, '', '/');
      this.readLocation_();
      this.message_ = '';
      return;
    }
    window.location.href = 'chrome://settings/privacy';
  }

  // --- Main page ----------------------------------------------------------

  protected onEnabledChange_(e: CustomEvent<boolean>) {
    this.proxy_.handler.setEnabled(e.detail);
  }

  protected onModeClick_(e: Event) {
    const mode = Number((e.currentTarget as HTMLElement).dataset['mode']);
    this.proxy_.handler.setMode(mode);
  }

  protected onResetTotalsClick_() {
    this.proxy_.handler.resetTotals();
  }

  protected listsOf_(group: ListGroup): FilterList[] {
    return this.state_ ? this.state_.lists.filter(l => l.group === group) :
                         [];
  }

  protected groupOn_(group: ListGroup): boolean {
    return this.listsOf_(group).some(l => l.enabled);
  }

  protected groupStatus_(row: GroupRow): string {
    const lists = this.listsOf_(row.group).filter(l => l.enabled);
    if (!lists.length) {
      return row.description;
    }
    const names: string[] = [];
    for (const l of lists) {
      const name = l.title.split(' - ')[0]!.replace(/ \d{4}$/, '');
      if (!names.includes(name)) {
        names.push(name);
      }
    }
    return `${names.join(', ')}. ${this.updateStatus_(lists)}`;
  }

  protected updateStatus_(lists: FilterList[]): string {
    const failed = lists.find(l => l.error);
    if (failed) {
      return failed.updatedMs ?
          `Couldn\u2019t update. Using the copy from ${
              formatDate(failed.updatedMs)}.` :
          'Couldn\u2019t update. Using the built-in copy.';
    }
    const newest = Math.max(0, ...lists.map(l => l.updatedMs));
    return newest ? `Updated ${formatAgo(newest)}` : 'Using the built-in copy';
  }

  protected listStatus_(list: FilterList): string {
    if (!list.enabled) {
      return list.optIn ? `Off unless you turn it on. ${list.license}` :
                          list.license;
    }
    return this.updateStatus_([list]);
  }

  protected onGroupChange_(e: CustomEvent<boolean>) {
    const group = Number((e.currentTarget as HTMLElement).dataset['group']);
    this.proxy_.handler.setGroupEnabled(group, e.detail);
  }

  protected onToggleGroupDetailsClick_(e: Event) {
    const group = Number((e.currentTarget as HTMLElement).dataset['group']);
    this.expandedGroup_ = this.expandedGroup_ === group ? -1 : group;
  }

  protected onListChange_(e: CustomEvent<boolean>) {
    const id = (e.currentTarget as HTMLElement).dataset['id'];
    if (id) {
      this.proxy_.handler.setListEnabled(id, e.detail);
    }
  }

  protected regionalLists_(): FilterList[] {
    return this.listsOf_(ListGroup.REGIONAL);
  }

  protected regionalLabel_(): string {
    const on = this.regionalLists_().filter(l => l.enabled);
    if (on.length) {
      return on.map(l => l.title).join(', ');
    }
    const lang = (this.state_?.uiLanguage || 'en').slice(0, 2);
    const hasOwn = this.regionalLists_().some(l => l.language === lang);
    return hasOwn || lang !== 'en' ? 'Off' : 'None needed for English';
  }

  protected onRegionalChange_(e: Event) {
    const id = (e.target as HTMLSelectElement).value;
    for (const l of this.regionalLists_()) {
      if (l.enabled !== (l.id === id)) {
        this.proxy_.handler.setListEnabled(l.id, l.id === id);
      }
    }
  }

  protected selectedRegional_(): string {
    return this.regionalLists_().find(l => l.enabled)?.id || '';
  }

  protected onAutoUpdateChange_(e: CustomEvent<boolean>) {
    this.proxy_.handler.setAutoUpdate(e.detail);
  }

  protected onUpdateNowClick_() {
    this.proxy_.handler.updateNow();
    this.message_ = 'Checking for updates\u2026';
  }

  // Allowed sites.

  protected async onShowAddSiteClick_() {
    this.addingSite_ = true;
    this.siteError_ = '';
    await this.updateComplete;
    this.shadowRoot?.querySelector<CrInputElement>('#siteInput')?.focus();
  }

  protected async onSiteKeydown_(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      this.addingSite_ = false;
    } else if (e.key === 'Enter') {
      await this.onAddSiteClick_();
    }
  }

  protected async onAddSiteClick_() {
    const input = this.shadowRoot?.querySelector<CrInputElement>('#siteInput');
    const value = input?.value.trim() || '';
    if (!value) {
      this.addingSite_ = false;
      return;
    }
    const {error} = await this.proxy_.handler.addAllowedSite(value);
    this.siteError_ = error;
    if (!error) {
      this.addingSite_ = false;
    }
  }

  protected onRemoveSiteClick_(e: Event) {
    const site = (e.currentTarget as HTMLElement).dataset['site'];
    if (site) {
      this.proxy_.handler.removeAllowedSite(site);
    }
  }

  protected onExportSitesClick_() {
    const sites = this.state_?.allowedSites.map(s => s.site) || [];
    download('orbverse-allowed-sites.txt', sites.join('\n') + '\n');
  }

  protected async onImportSitesClick_() {
    const text = await pickTextFile();
    if (text === null) {
      return;
    }
    let added = 0;
    for (const line of splitLines(text)) {
      if (line.startsWith('#') || line.startsWith('!')) {
        continue;
      }
      const {error} = await this.proxy_.handler.addAllowedSite(line);
      if (!error) {
        added++;
      }
    }
    this.message_ = added === 1 ? '1 site added' : `${added} sites added`;
  }

  // Lists by address.

  protected async onShowAddListClick_() {
    this.addingList_ = true;
    this.listError_ = '';
    await this.updateComplete;
    this.shadowRoot?.querySelector<CrInputElement>('#listInput')?.focus();
  }

  protected async onListKeydown_(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      this.addingList_ = false;
    } else if (e.key === 'Enter') {
      await this.onAddListClick_();
    }
  }

  protected async onAddListClick_() {
    const input = this.shadowRoot?.querySelector<CrInputElement>('#listInput');
    const value = input?.value.trim() || '';
    if (!value) {
      this.addingList_ = false;
      return;
    }
    const {error} = await this.proxy_.handler.addCustomList(value);
    this.listError_ = error;
    if (!error) {
      this.addingList_ = false;
    }
  }

  protected onRemoveListClick_(e: Event) {
    const url = (e.currentTarget as HTMLElement).dataset['url'];
    if (url) {
      this.proxy_.handler.removeCustomList(url);
    }
  }

  protected customListStatus_(updatedMs: number, error: string): string {
    if (error) {
      return updatedMs ? `Couldn\u2019t update. Using the copy from ${
                             formatDate(updatedMs)}.` :
                         `Couldn\u2019t download: ${error}`;
    }
    return updatedMs ? `Updated ${formatAgo(updatedMs)}` : 'Downloading\u2026';
  }

  protected totalsLine_(): string {
    const t = this.state_?.totals;
    if (!t) {
      return '';
    }
    return `${formatCount(t.ads)} ads, ${formatCount(t.trackers)} trackers, ${
        formatCount(t.cookieNotices)} cookie notices`;
  }

  protected totalsSub_(): string {
    const t = this.state_?.totals;
    if (!t || !t.available) {
      return 'Private windows aren\u2019t counted.';
    }
    const since = t.sinceMs ? ` since ${formatDate(t.sinceMs)}` : '';
    return `Counted on this device${
        since}. Private windows aren\u2019t counted.`;
  }

  // --- Rules subpage ------------------------------------------------------

  protected rules_(): string[] {
    return splitLines(this.state_?.customRules || '');
  }

  protected rulesCountLabel_(): string {
    const n = this.rules_().filter(r => !r.startsWith('!')).length;
    return n === 0 ? 'None' : n === 1 ? '1 rule' : `${n} rules`;
  }

  private saveRules_(rules: string[]) {
    this.proxy_.handler.setCustomRules(rules.join('\n'));
  }

  protected onRemoveRuleClick_(e: Event) {
    const index = Number((e.currentTarget as HTMLElement).dataset['index']);
    const rules = this.rules_();
    rules.splice(index, 1);
    this.saveRules_(rules);
  }

  protected async onShowAddRuleClick_() {
    this.addingRule_ = true;
    await this.updateComplete;
    this.shadowRoot?.querySelector<CrInputElement>('#ruleInput')?.focus();
  }

  protected onRuleKeydown_(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      this.addingRule_ = false;
    } else if (e.key === 'Enter') {
      this.onAddRuleClick_();
    }
  }

  protected onAddRuleClick_() {
    const input = this.shadowRoot?.querySelector<CrInputElement>('#ruleInput');
    const value = input?.value.trim() || '';
    if (value) {
      const rules = this.rules_();
      if (!rules.includes(value)) {
        rules.push(value);
        this.saveRules_(rules);
      }
    }
    this.addingRule_ = false;
  }

  protected async onImportRulesClick_() {
    const text = await pickTextFile();
    if (text === null) {
      return;
    }
    const rules = this.rules_();
    let added = 0;
    for (const line of splitLines(text)) {
      // Skip list headers such as "[Adblock Plus 2.0]".
      if (line.startsWith('[') || rules.includes(line)) {
        continue;
      }
      rules.push(line);
      added++;
    }
    this.saveRules_(rules);
    this.message_ = added === 1 ? '1 rule added' : `${added} rules added`;
  }

  protected onExportRulesClick_() {
    download('orbverse-rules.txt', this.rules_().join('\n') + '\n');
  }

  // --- Internals ----------------------------------------------------------

  // --- Template helpers (the Lit template rules keep logic out of
  // adblock_app.html.ts) -----------------------------------------------------

  protected groups_: GroupRow[] = GROUPS;

  protected isMainView_(): boolean {
    return this.view_ !== View.RULES && this.view_ !== View.INTERNALS;
  }

  protected isRulesView_(): boolean {
    return this.view_ === View.RULES;
  }

  protected isInternalsView_(): boolean {
    return this.view_ === View.INTERNALS;
  }

  protected isEnabled_(): boolean {
    return !!this.state_?.enabled;
  }

  protected isAggressive_(): boolean {
    return this.state_?.mode === 1;
  }

  protected totalsAvailable_(): boolean {
    return !!this.state_?.totals.available;
  }

  protected isAutoUpdate_(): boolean {
    return !!this.state_?.autoUpdate;
  }

  protected isGroupExpanded_(group: ListGroup): boolean {
    return this.expandedGroup_ === group;
  }

  protected allowedSites_(): State['allowedSites'] {
    return this.state_?.allowedSites || [];
  }

  protected customLists_(): State['customLists'] {
    return this.state_?.customLists || [];
  }

  protected stateLists_(): FilterList[] {
    return this.state_?.lists || [];
  }

  protected describeRule_(rule: string): string {
    return describeRule(rule);
  }

  protected formatCount_(n: number): string {
    return formatCount(n);
  }

  protected customListUpdated_(updatedMs: number): string {
    return updatedMs ? new Date(updatedMs).toLocaleString('en-GB') : 'never';
  }

  protected formatBytes_(n: number): string {
    if (n >= 1024 * 1024) {
      return `${(n / (1024 * 1024)).toFixed(1)} MB`;
    }
    return n >= 1024 ? `${Math.round(n / 1024)} KB` : `${n} B`;
  }

  protected listUpdated_(list: FilterList): string {
    return list.updatedMs ? new Date(list.updatedMs).toLocaleString('en-GB') :
                            'built-in / never';
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'adblock-app': AdblockAppElement;
  }
}

customElements.define(AdblockAppElement.is, AdblockAppElement);
