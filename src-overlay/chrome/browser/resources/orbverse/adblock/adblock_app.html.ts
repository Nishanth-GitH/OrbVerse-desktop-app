// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html, nothing} from '//resources/lit/v3_0/lit.rollup.js';

import type {AdblockAppElement} from './adblock_app.js';

// Lucide icons (ISC), 24 px canvas, stroke 1.5, shown at 16 px, inlined in
// the template (the Lit template rules allow no helper functions or local
// constants in this file). One template, three views: the main page, "Your
// rules" and orbverse://adblock-internals.
export function getHtml(this: AdblockAppElement) {
  // clang-format off
  return html`<main>
${this.isMainView_() && this.state_ ? html`
<header>
  <button class="back" @click="${this.onBackClick_}"
      aria-label="Back to Privacy" title="Back to Privacy">
    <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
      <path d="m12 19-7-7 7-7"></path><path d="M19 12H5"></path>
    </svg>
  </button>
  <h1>Ad blocker</h1>
</header>

<section>
  <div class="setting">
    <div class="text">
      <div id="enabledLabel">Ad blocker</div>
      <div class="sub">Blocks ads, trackers and cookie notices on every
        site</div>
    </div>
    <cr-toggle ?checked="${this.isEnabled_()}" aria-labelledby="enabledLabel"
        @change="${this.onEnabledChange_}"></cr-toggle>
  </div>
  <div class="setting">
    <div class="text">
      <div id="modeLabel">Blocking</div>
      <div class="sub">${this.isAggressive_() ?
          'Also blocks ads that come from the site itself, annoyances and ' +
              'tracking in links. A few more pages may break.' :
          'Aggressive also blocks ads that come from the site itself. A few ' +
              'more pages may break.'}</div>
    </div>
    <div class="segmented" role="group" aria-labelledby="modeLabel">
      <button data-mode="0" aria-pressed="${!this.isAggressive_()}"
          @click="${this.onModeClick_}">Standard</button>
      <button data-mode="1" aria-pressed="${this.isAggressive_()}"
          @click="${this.onModeClick_}">Aggressive</button>
    </div>
  </div>
</section>

<section>
  <h2>Blocked so far</h2>
  <div class="setting">
    <div class="text">
      <div>${this.totalsLine_()}</div>
      <div class="sub">${this.totalsSub_()}</div>
    </div>
    ${this.totalsAvailable_() ? html`
      <cr-button class="pill" @click="${this.onResetTotalsClick_}">Reset</cr-button>
    ` : nothing}
  </div>
</section>

<section>
  <h2>Lists</h2>
  ${this.groups_.map(row => html`
    <div class="setting entering">
      <button class="text disclosure" data-group="${row.group}"
          aria-expanded="${this.isGroupExpanded_(row.group)}"
          @click="${this.onToggleGroupDetailsClick_}">
        <div id="group${row.group}">${row.title}</div>
        <div class="sub">${this.groupStatus_(row)}</div>
      </button>
      <cr-toggle ?checked="${this.groupOn_(row.group)}"
          ?disabled="${!this.listsOf_(row.group).length}"
          data-group="${row.group}" aria-labelledby="group${row.group}"
          @change="${this.onGroupChange_}"></cr-toggle>
    </div>
    ${this.isGroupExpanded_(row.group) ? html`
      <div class="details">
        ${this.listsOf_(row.group).map(list => html`
          <div class="setting small">
            <div class="text">
              <div id="list-${list.id}">${list.title}</div>
              <div class="sub">${this.listStatus_(list)}</div>
            </div>
            <cr-toggle ?checked="${list.enabled}" data-id="${list.id}"
                aria-labelledby="list-${list.id}"
                @change="${this.onListChange_}"></cr-toggle>
          </div>`)}
      </div>` : nothing}`)}
  <div class="setting">
    <div class="text"><div id="regionalLabel">Regional</div>
      <div class="sub">${this.regionalLabel_()}</div></div>
    <select class="md-select" aria-labelledby="regionalLabel"
        @change="${this.onRegionalChange_}">
      <option value="" ?selected="${!this.selectedRegional_()}">None</option>
      ${this.regionalLists_().map(l => html`
        <option value="${l.id}" ?selected="${l.enabled}">${l.title}</option>`)}
    </select>
  </div>
  <div class="setting">
    <div class="text"><div id="autoLabel">Update lists automatically</div></div>
    <cr-toggle ?checked="${this.isAutoUpdate_()}" aria-labelledby="autoLabel"
        @change="${this.onAutoUpdateChange_}"></cr-toggle>
  </div>
  <div class="actions-row">
    <span class="message" role="status">${this.message_}</span>
    <cr-button class="pill strong" @click="${this.onUpdateNowClick_}">
      Update now
    </cr-button>
  </div>
  <p class="note">Lists come from EasyList, uBlock Origin and other open
    projects. Orbverse fetches them from their sites about once a day. The
    built-in copies of EasyList, EasyPrivacy and EasyList Cookie are used
    under CC BY-SA 3.0; see <a href="chrome://credits">chrome://credits</a>.
  </p>
</section>

<section>
  <h2>Allowed sites</h2>
  ${!this.allowedSites_().length ? html`
    <div class="empty">No sites. Turn the ad blocker off for a site from the
      shield in the address bar.</div>` : nothing}
  ${this.allowedSites_().map(site => html`
    <div class="row entering">
      <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
        <circle cx="12" cy="12" r="10"></circle>
        <path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"></path>
        <path d="M2 12h20"></path>
      </svg>
      <div class="text">
        <div>${site.site}</div>
        <div class="sub">${site.allOff ? 'All protections are off here' :
                                         'Ads and trackers allowed'}</div>
      </div>
      <cr-icon-button iron-icon="cr:close" data-site="${site.site}"
          title="Block ads on ${site.site} again"
          aria-label="Block ads on ${site.site} again"
          @click="${this.onRemoveSiteClick_}"></cr-icon-button>
    </div>`)}
  ${this.addingSite_ ? html`
    <div class="row">
      <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
        <circle cx="12" cy="12" r="10"></circle>
        <path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"></path>
        <path d="M2 12h20"></path>
      </svg>
      <cr-input id="siteInput" class="grow" placeholder="example.com"
          aria-label="Site to allow" error-message="${this.siteError_}"
          ?invalid="${!!this.siteError_}"
          @keydown="${this.onSiteKeydown_}"></cr-input>
      <cr-button class="pill" @click="${this.onAddSiteClick_}">Add</cr-button>
    </div>` : nothing}
  <div class="actions-row">
    <cr-button class="text" @click="${this.onImportSitesClick_}">Import</cr-button>
    <cr-button class="text" ?disabled="${!this.allowedSites_().length}"
        @click="${this.onExportSitesClick_}">Export</cr-button>
    <cr-button class="pill strong" @click="${this.onShowAddSiteClick_}">
      Add a site
    </cr-button>
  </div>
</section>

<section>
  <button class="setting link" @click="${this.onOpenRulesClick_}">
    <div class="text"><div>Your rules</div></div>
    <span class="value">${this.rulesCountLabel_()}</span>
    <svg class="chevron" viewBox="0 0 24 24" aria-hidden="true">
      <path d="m9 18 6-6-6-6"></path>
    </svg>
  </button>
  ${this.customLists_().map(list => html`
    <div class="row entering">
      <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
        <path d="M3 6h18"></path>
        <path d="M7 12h10"></path>
        <path d="M10 18h4"></path>
      </svg>
      <div class="text">
        <div class="url">${list.url}</div>
        <div class="sub">${this.customListStatus_(list.updatedMs,
                                                  list.error)}</div>
      </div>
      <cr-icon-button iron-icon="cr:close" data-url="${list.url}"
          title="Remove list" aria-label="Remove ${list.url}"
          @click="${this.onRemoveListClick_}"></cr-icon-button>
    </div>`)}
  ${this.addingList_ ? html`
    <div class="row">
      <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
        <path d="M3 6h18"></path>
        <path d="M7 12h10"></path>
        <path d="M10 18h4"></path>
      </svg>
      <cr-input id="listInput" class="grow"
          placeholder="https://example.com/list.txt"
          aria-label="Address of the list" error-message="${this.listError_}"
          ?invalid="${!!this.listError_}"
          @keydown="${this.onListKeydown_}"></cr-input>
      <cr-button class="pill" @click="${this.onAddListClick_}">Add</cr-button>
    </div>` : html`
    <div class="setting">
      <div class="text">
        <div>A list by its address</div>
        <div class="sub">Updates like the lists above. It can't run fix
          scripts.</div>
      </div>
      <cr-button class="pill" @click="${this.onShowAddListClick_}">Add</cr-button>
    </div>`}
  <p class="note">Blocking runs in private windows too. Nothing from a private
    window is counted.</p>
</section>` : nothing}
${this.isRulesView_() ? html`
<header>
  <button class="back" @click="${this.onBackClick_}"
      aria-label="Back to Ad blocker" title="Back to Ad blocker">
    <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
      <path d="m12 19-7-7 7-7"></path><path d="M19 12H5"></path>
    </svg>
  </button>
  <h1>Your rules</h1>
</header>
<section>
  ${!this.rules_().length ? html`
    <div class="empty">No rules yet.</div>` : nothing}
  ${this.rules_().map((rule, index) => html`
    <div class="row entering">
      <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
        <path d="m16 18 6-6-6-6"></path>
        <path d="m8 6-6 6 6 6"></path>
      </svg>
      <div class="text">
        <div class="mono">${rule}</div>
        <div class="sub">${this.describeRule_(rule)}</div>
      </div>
      <cr-icon-button iron-icon="cr:close" data-index="${index}"
          title="Remove rule" aria-label="Remove rule ${rule}"
          @click="${this.onRemoveRuleClick_}"></cr-icon-button>
    </div>`)}
  ${this.addingRule_ ? html`
    <div class="row">
      <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
        <path d="m16 18 6-6-6-6"></path>
        <path d="m8 6-6 6 6 6"></path>
      </svg>
      <cr-input id="ruleInput" class="grow mono"
          placeholder="example.com##.promo" aria-label="New rule"
          @keydown="${this.onRuleKeydown_}"></cr-input>
      <cr-button class="pill" @click="${this.onAddRuleClick_}">Add</cr-button>
    </div>` : nothing}
  <div class="actions-row">
    <span class="message" role="status">${this.message_}</span>
    <cr-button class="pill strong" @click="${this.onShowAddRuleClick_}">
      Add a rule
    </cr-button>
  </div>
</section>
<section>
  <div class="setting">
    <div class="text">
      <div>Import</div>
      <div class="sub">A .txt file of rules, such as uBlock Origin's My
        filters</div>
    </div>
    <cr-button class="pill" @click="${this.onImportRulesClick_}">
      Choose file
    </cr-button>
  </div>
  <div class="setting">
    <div class="text">
      <div>Export</div>
      <div class="sub">Saves your rules as a .txt file</div>
    </div>
    <cr-button class="pill" ?disabled="${!this.rules_().length}"
        @click="${this.onExportRulesClick_}">Export</cr-button>
  </div>
  <p class="note">Rules use the same syntax as uBlock Origin and Adblock
    Plus. They apply to pages you open from now on.</p>
</section>` : nothing}
${this.isInternalsView_() ? html`
<header><h1>Ad blocker internals</h1></header>
${this.internals_ ? html`
<section>
  <table class="facts">
    <tr><th>Engine</th><td>${this.internals_.engineVersion}</td></tr>
    <tr><th>Ready</th><td>${this.internals_.engineReady ? 'yes' : 'no'}</td></tr>
    <tr><th>Default engine loaded</th>
      <td>${this.internals_.hasDefaultEngine ? 'yes' : 'no'}
        (${this.formatBytes_(this.internals_.defaultDatBytes)})</td></tr>
    <tr><th>Scriptlet resources</th>
      <td>${this.internals_.resourcesBytes ? this.formatBytes_(this.internals_.resourcesBytes) :
                               'not loaded'}</td></tr>
    <tr><th>Requests let through at start-up</th>
      <td>${this.formatCount_(this.internals_.coldStartPassThrough)}</td></tr>
    <tr><th>Sites with cosmetic filtering paused</th>
      <td>${this.internals_.suspendedSites}</td></tr>
    <tr><th>Data folder</th><td class="mono">${this.internals_.dataDir}</td></tr>
  </table>
</section>` : nothing}
${this.state_ ? html`
<section>
  <h2>Lists</h2>
  <table class="lists">
    <tr><th>List</th><th>On</th><th>Updated</th><th>Rules</th><th>Error</th>
    </tr>
    ${this.stateLists_().map(l => html`
      <tr><td>${l.title}<div class="sub mono">${l.id}</div></td>
        <td>${l.enabled ? 'on' : ''}</td><td>${this.listUpdated_(l)}</td>
        <td>${l.ruleLines ? this.formatCount_(l.ruleLines) : ''}</td>
        <td>${l.error}</td></tr>`)}
    ${this.customLists_().map(l => html`
      <tr><td class="url">${l.url}</td><td>on</td>
        <td>${this.customListUpdated_(l.updatedMs)}</td>
        <td>${l.ruleLines ? this.formatCount_(l.ruleLines) : ''}</td>
        <td>${l.error}</td></tr>`)}
  </table>
  <div class="actions-row">
    <span class="message" role="status">${this.message_}</span>
    <cr-button class="pill strong" @click="${this.onUpdateNowClick_}">
      Update now
    </cr-button>
  </div>
</section>` : nothing}` : nothing}
</main>`;
  // clang-format on
}
