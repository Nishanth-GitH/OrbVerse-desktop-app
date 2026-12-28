// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

import {html, nothing} from '//resources/lit/v3_0/lit.rollup.js';

import type {AdblockAppElement} from './adblock_app.js';
import {describeRule, formatCount, GROUPS, View} from './adblock_util.js';

// Lucide icons (ISC), 24 px canvas, stroke 1.5, shown at 16 px.
function globeIcon() {
  return html`<svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
    <circle cx="12" cy="12" r="10"></circle>
    <path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"></path>
    <path d="M2 12h20"></path>
  </svg>`;
}

function codeIcon() {
  return html`<svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
    <path d="m16 18 6-6-6-6"></path>
    <path d="m8 6-6 6 6 6"></path>
  </svg>`;
}

function listIcon() {
  return html`<svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
    <path d="M3 6h18"></path>
    <path d="M7 12h10"></path>
    <path d="M10 18h4"></path>
  </svg>`;
}

function chevron(open = false) {
  return html`<svg class="chevron ${open ? 'open' : ''}" viewBox="0 0 24 24"
      aria-hidden="true"><path d="m9 18 6-6-6-6"></path></svg>`;
}

function backArrow(this: AdblockAppElement, label: string) {
  return html`<button class="back" @click="${this.onBack_}"
      aria-label="${label}" title="${label}">
    <svg class="row-icon" viewBox="0 0 24 24" aria-hidden="true">
      <path d="m12 19-7-7 7-7"></path><path d="M19 12H5"></path>
    </svg>
  </button>`;
}

function mainView(this: AdblockAppElement) {
  const s = this.state_;
  if (!s) {
    return nothing;
  }
  const aggressive = s.mode === 1;
  // clang-format off
  return html`
<header>
  ${backArrow.call(this, 'Back to Privacy')}
  <h1>Ad blocker</h1>
</header>

<section>
  <div class="setting">
    <div class="text">
      <div id="enabledLabel">Ad blocker</div>
      <div class="sub">Blocks ads, trackers and cookie notices on every
        site</div>
    </div>
    <cr-toggle ?checked="${s.enabled}" aria-labelledby="enabledLabel"
        @change="${this.onEnabledChange_}"></cr-toggle>
  </div>
  <div class="setting">
    <div class="text">
      <div id="modeLabel">Blocking</div>
      <div class="sub">${aggressive ?
          'Also blocks ads that come from the site itself, annoyances and ' +
              'tracking in links. A few more pages may break.' :
          'Aggressive also blocks ads that come from the site itself. A few ' +
              'more pages may break.'}</div>
    </div>
    <div class="segmented" role="group" aria-labelledby="modeLabel">
      <button data-mode="0" aria-pressed="${!aggressive}"
          @click="${this.onModeClick_}">Standard</button>
      <button data-mode="1" aria-pressed="${aggressive}"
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
    ${s.totals.available ? html`
      <cr-button class="pill" @click="${this.onResetTotals_}">Reset</cr-button>
    ` : nothing}
  </div>
</section>

<section>
  <h2>Lists</h2>
  ${GROUPS.map(row => {
    const lists = this.listsOf_(row.group);
    const open = this.expandedGroup_ === row.group;
    return html`
    <div class="setting entering">
      <button class="text disclosure" data-group="${row.group}"
          aria-expanded="${open}" @click="${this.onToggleGroupDetails_}">
        <div id="group${row.group}">${row.title}</div>
        <div class="sub">${this.groupStatus_(row)}</div>
      </button>
      <cr-toggle ?checked="${this.groupOn_(row.group)}"
          ?disabled="${!lists.length}" data-group="${row.group}"
          aria-labelledby="group${row.group}"
          @change="${this.onGroupChange_}"></cr-toggle>
    </div>
    ${open ? html`
      <div class="details">
        ${lists.map(list => html`
          <div class="setting small">
            <div class="text">
              <div id="list-${list.id}">${list.title}</div>
              <div class="sub">${this.listStatus_(list)}</div>
            </div>
            <cr-toggle ?checked="${list.enabled}" data-id="${list.id}"
                aria-labelledby="list-${list.id}"
                @change="${this.onListChange_}"></cr-toggle>
          </div>`)}
      </div>` : nothing}`;
  })}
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
    <cr-toggle ?checked="${s.autoUpdate}" aria-labelledby="autoLabel"
        @change="${this.onAutoUpdateChange_}"></cr-toggle>
  </div>
  <div class="actions-row">
    <span class="message" role="status">${this.message_}</span>
    <cr-button class="pill strong" @click="${this.onUpdateNow_}">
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
  ${s.allowedSites.length ? nothing : html`
    <div class="empty">No sites. Turn the ad blocker off for a site from the
      shield in the address bar.</div>`}
  ${s.allowedSites.map(site => html`
    <div class="row entering">
      ${globeIcon()}
      <div class="text">
        <div>${site.site}</div>
        <div class="sub">${site.allOff ? 'All protections are off here' :
                                         'Ads and trackers allowed'}</div>
      </div>
      <cr-icon-button iron-icon="cr:close" data-site="${site.site}"
          title="Block ads on ${site.site} again"
          aria-label="Block ads on ${site.site} again"
          @click="${this.onRemoveSite_}"></cr-icon-button>
    </div>`)}
  ${this.addingSite_ ? html`
    <div class="row">
      ${globeIcon()}
      <cr-input id="siteInput" class="grow" placeholder="example.com"
          aria-label="Site to allow" error-message="${this.siteError_}"
          ?invalid="${!!this.siteError_}"
          @keydown="${this.onSiteKeydown_}"></cr-input>
      <cr-button class="pill" @click="${this.commitSite_}">Add</cr-button>
    </div>` : nothing}
  <div class="actions-row">
    <cr-button class="text" @click="${this.onImportSites_}">Import</cr-button>
    <cr-button class="text" ?disabled="${!s.allowedSites.length}"
        @click="${this.onExportSites_}">Export</cr-button>
    <cr-button class="pill strong" @click="${this.onShowAddSite_}">
      Add a site
    </cr-button>
  </div>
</section>

<section>
  <button class="setting link" @click="${this.onOpenRules_}">
    <div class="text"><div>Your rules</div></div>
    <span class="value">${this.rulesCountLabel_()}</span>
    ${chevron()}
  </button>
  ${s.customLists.map(list => html`
    <div class="row entering">
      ${listIcon()}
      <div class="text">
        <div class="url">${list.url}</div>
        <div class="sub">${this.customListStatus_(list.updatedMs,
                                                  list.error)}</div>
      </div>
      <cr-icon-button iron-icon="cr:close" data-url="${list.url}"
          title="Remove list" aria-label="Remove ${list.url}"
          @click="${this.onRemoveList_}"></cr-icon-button>
    </div>`)}
  ${this.addingList_ ? html`
    <div class="row">
      ${listIcon()}
      <cr-input id="listInput" class="grow"
          placeholder="https://example.com/list.txt"
          aria-label="Address of the list" error-message="${this.listError_}"
          ?invalid="${!!this.listError_}"
          @keydown="${this.onListKeydown_}"></cr-input>
      <cr-button class="pill" @click="${this.commitList_}">Add</cr-button>
    </div>` : html`
    <div class="setting">
      <div class="text">
        <div>A list by its address</div>
        <div class="sub">Updates like the lists above. It can't run fix
          scripts.</div>
      </div>
      <cr-button class="pill" @click="${this.onShowAddList_}">Add</cr-button>
    </div>`}
  <p class="note">Blocking runs in private windows too. Nothing from a private
    window is counted.</p>
</section>`;
  // clang-format on
}

function rulesView(this: AdblockAppElement) {
  const rules = this.rules_();
  // clang-format off
  return html`
<header>
  ${backArrow.call(this, 'Back to Ad blocker')}
  <h1>Your rules</h1>
</header>
<section>
  ${rules.length ? nothing : html`
    <div class="empty">No rules yet.</div>`}
  ${rules.map((rule, index) => html`
    <div class="row entering">
      ${codeIcon()}
      <div class="text">
        <div class="mono">${rule}</div>
        <div class="sub">${describeRule(rule)}</div>
      </div>
      <cr-icon-button iron-icon="cr:close" data-index="${index}"
          title="Remove rule" aria-label="Remove rule ${rule}"
          @click="${this.onRemoveRule_}"></cr-icon-button>
    </div>`)}
  ${this.addingRule_ ? html`
    <div class="row">
      ${codeIcon()}
      <cr-input id="ruleInput" class="grow mono"
          placeholder="example.com##.promo" aria-label="New rule"
          @keydown="${this.onRuleKeydown_}"></cr-input>
      <cr-button class="pill" @click="${this.commitRule_}">Add</cr-button>
    </div>` : nothing}
  <div class="actions-row">
    <span class="message" role="status">${this.message_}</span>
    <cr-button class="pill strong" @click="${this.onShowAddRule_}">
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
    <cr-button class="pill" @click="${this.onImportRules_}">
      Choose file
    </cr-button>
  </div>
  <div class="setting">
    <div class="text">
      <div>Export</div>
      <div class="sub">Saves your rules as a .txt file</div>
    </div>
    <cr-button class="pill" ?disabled="${!rules.length}"
        @click="${this.onExportRules_}">Export</cr-button>
  </div>
  <p class="note">Rules use the same syntax as uBlock Origin and Adblock
    Plus. They apply to pages you open from now on.</p>
</section>`;
  // clang-format on
}

function internalsView(this: AdblockAppElement) {
  const i = this.internals_;
  const s = this.state_;
  // clang-format off
  return html`
<header><h1>Ad blocker internals</h1></header>
${i ? html`
<section>
  <table class="facts">
    <tr><th>Engine</th><td>${i.engineVersion}</td></tr>
    <tr><th>Ready</th><td>${i.engineReady ? 'yes' : 'no'}</td></tr>
    <tr><th>Default engine loaded</th>
      <td>${i.hasDefaultEngine ? 'yes' : 'no'}
        (${this.formatBytes_(i.defaultDatBytes)})</td></tr>
    <tr><th>Scriptlet resources</th>
      <td>${i.resourcesBytes ? this.formatBytes_(i.resourcesBytes) :
                               'not loaded'}</td></tr>
    <tr><th>Requests let through at start-up</th>
      <td>${formatCount(i.coldStartPassThrough)}</td></tr>
    <tr><th>Sites with cosmetic filtering paused</th>
      <td>${i.suspendedSites}</td></tr>
    <tr><th>Data folder</th><td class="mono">${i.dataDir}</td></tr>
  </table>
</section>` : nothing}
${s ? html`
<section>
  <h2>Lists</h2>
  <table class="lists">
    <tr><th>List</th><th>On</th><th>Updated</th><th>Rules</th><th>Error</th>
    </tr>
    ${s.lists.map(l => html`
      <tr><td>${l.title}<div class="sub mono">${l.id}</div></td>
        <td>${l.enabled ? 'on' : ''}</td><td>${this.listUpdated_(l)}</td>
        <td>${l.ruleLines ? formatCount(l.ruleLines) : ''}</td>
        <td>${l.error}</td></tr>`)}
    ${s.customLists.map(l => html`
      <tr><td class="url">${l.url}</td><td>on</td>
        <td>${l.updatedMs ? new Date(l.updatedMs).toLocaleString('en-GB') :
                            'never'}</td>
        <td>${l.ruleLines ? formatCount(l.ruleLines) : ''}</td>
        <td>${l.error}</td></tr>`)}
  </table>
  <div class="actions-row">
    <span class="message" role="status">${this.message_}</span>
    <cr-button class="pill strong" @click="${this.onUpdateNow_}">
      Update now
    </cr-button>
  </div>
</section>` : nothing}`;
  // clang-format on
}

export function getHtml(this: AdblockAppElement) {
  let body;
  switch (this.view_) {
    case View.RULES:
      body = rulesView.call(this);
      break;
    case View.INTERNALS:
      body = internalsView.call(this);
      break;
    default:
      body = mainView.call(this);
  }
  return html`<main>${body}</main>`;
}
