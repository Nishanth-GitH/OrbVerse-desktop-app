// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The Orbverse new tab page (design/pictures/NewTab*.png): the search box and
// its suggestions, the lists under the shortcuts and the Customise panel. The
// shortcuts themselves are <cr-most-visited orbverse>. Nothing here reaches
// the network: searches are a navigation to the default engine's own results
// page, suggestions come from this profile's history, and icons come from the
// local favicon database (chrome://favicon2).

import 'chrome://resources/cr_elements/cr_toggle/cr_toggle.js';

import type {CrToggleElement} from 'chrome://resources/cr_elements/cr_toggle/cr_toggle.js';
import {getFaviconForPageURL} from 'chrome://resources/js/icon.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';

import type {OrbverseClosedTab, OrbverseHandlerRemote, OrbversePageCallbackRouter, OrbverseSavedGroup, OrbverseSuggestion} from './new_tab_page_third_party.mojom-webui.js';

// Page switches kept on this device, in the page's own storage. The shortcut
// switches are NTP prefs instead (shared with the shortcuts component).
const STORAGE_PREFIX = 'orbverse.ntp.';
const BACKGROUNDS = ['none', 'winter', 'dusk', 'pines', 'own'];
// A picture of the person's own is scaled to fit this many pixels wide
// before it is kept, so it fits in the page's storage.
const OWN_PICTURE_MAX_WIDTH = 2560;
// Tile column width (648 / 6) and the most per row.
const SHORTCUT_COLUMN = 108;
const SHORTCUT_COLUMNS = 6;

function getElement<T extends HTMLElement>(id: string): T {
  const element = document.getElementById(id);
  if (!element) {
    throw new Error(`Missing #${id}`);
  }
  return element as T;
}

function readFlag(name: string, fallback: boolean): boolean {
  const value = window.localStorage.getItem(STORAGE_PREFIX + name);
  return value === null ? fallback : value === 'true';
}

function writeFlag(name: string, value: boolean) {
  window.localStorage.setItem(STORAGE_PREFIX + name, String(value));
}

function hostOf(url: string): string {
  try {
    return new URL(url).hostname.replace(/^www\./, '');
  } catch {
    return '';
  }
}

function makeFavicon(url: string): HTMLSpanElement {
  const icon = document.createElement('span');
  icon.className = 'favicon';
  icon.setAttribute('aria-hidden', 'true');
  icon.style.backgroundImage = getFaviconForPageURL(url, false);
  return icon;
}

function makeText(className: string, text: string): HTMLSpanElement {
  const span = document.createElement('span');
  span.className = className;
  span.textContent = text;
  return span;
}

export class OrbverseNtp {
  private handler_: OrbverseHandlerRemote;
  private input_: HTMLInputElement;
  private suggestions_: HTMLElement;
  private rows_: OrbverseSuggestion[] = [];
  private selected_: number = -1;
  private query_: string = '';
  private customLinks_: boolean = true;
  private shortcutsVisible_: boolean = true;

  constructor(
      handler: OrbverseHandlerRemote, router: OrbversePageCallbackRouter) {
    this.handler_ = handler;
    this.input_ = getElement<HTMLInputElement>('searchInput');
    this.suggestions_ = getElement('suggestions');

    router.listsChanged.addListener(() => this.refreshLists_());
    document.addEventListener('visibilitychange', () => {
      if (document.visibilityState === 'visible') {
        this.refreshLists_();
      }
    });

    this.setUpSearch_();
    this.setUpCustomise_();
    this.setUpShortcuts_();
    this.applySwitches_();
    this.applyBackground_();
    this.refreshLists_();
    if (readFlag('search', true)) {
      this.input_.focus();
    }
  }

  // Search box ---------------------------------------------------------------

  private setUpSearch_() {
    this.input_.addEventListener('input', () => this.onInput_());
    this.input_.addEventListener('keydown', e => this.onKeydown_(e));
    this.input_.addEventListener('blur', () => {
      // Let a click on a suggestion land first.
      setTimeout(() => this.closeSuggestions_(), 150);
    });
  }

  private async onInput_() {
    const query = this.input_.value.trim();
    this.query_ = query;
    if (!query) {
      this.closeSuggestions_();
      return;
    }
    const {suggestions} = await this.handler_.getSuggestions(query);
    if (query !== this.query_) {
      return;
    }
    this.rows_ = suggestions;
    this.selected_ = -1;
    this.renderSuggestions_();
  }

  private onKeydown_(e: KeyboardEvent) {
    const count = this.rows_.length + (this.query_ ? 1 : 0);
    if (e.key === 'ArrowDown' && count > 0) {
      e.preventDefault();
      this.selected_ = (this.selected_ + 1) % count;
      this.renderSuggestions_();
    } else if (e.key === 'ArrowUp' && count > 0) {
      e.preventDefault();
      this.selected_ = this.selected_ <= 0 ? count - 1 : this.selected_ - 1;
      this.renderSuggestions_();
    } else if (e.key === 'Enter') {
      e.preventDefault();
      this.runSelected_();
    } else if (e.key === 'Escape') {
      this.input_.value = '';
      this.query_ = '';
      this.closeSuggestions_();
    }
  }

  private runSelected_() {
    // Row 0 is "Search", then the pages from history.
    const row = this.selected_ > 0 ? this.rows_[this.selected_ - 1] : undefined;
    if (row) {
      this.handler_.openUrl(row.url);
    } else if (this.input_.value.trim()) {
      this.handler_.search(this.input_.value);
    }
  }

  private renderSuggestions_() {
    this.suggestions_.replaceChildren();
    if (!this.query_) {
      this.closeSuggestions_();
      return;
    }
    const search = this.makeSuggestion_(0, null);
    this.suggestions_.appendChild(search);
    this.rows_.forEach((row, index) => {
      this.suggestions_.appendChild(this.makeSuggestion_(index + 1, row));
    });
    this.suggestions_.hidden = false;
    this.input_.setAttribute('aria-expanded', 'true');
  }

  private makeSuggestion_(index: number, row: OrbverseSuggestion|null):
      HTMLButtonElement {
    const button = document.createElement('button');
    button.className = 'suggestion';
    button.tabIndex = -1;
    button.setAttribute('role', 'option');
    button.setAttribute(
        'aria-selected', index === this.selected_ ? 'true' : 'false');
    if (row) {
      button.appendChild(makeFavicon(row.url));
      button.appendChild(makeText('title', row.title || hostOf(row.url)));
      button.appendChild(makeText('host', hostOf(row.url)));
    } else {
      button.appendChild(this.makeSearchIcon_());
      button.appendChild(makeText('title', this.query_));
      button.appendChild(makeText('host', ''));
      button.appendChild(
          makeText('kind', loadTimeData.getString('orbverseSearchRow')));
    }
    button.addEventListener('mousedown', e => e.preventDefault());
    button.addEventListener('click', () => {
      this.selected_ = index;
      this.runSelected_();
    });
    return button;
  }

  private makeSearchIcon_(): SVGSVGElement {
    const svgNs = 'http://www.w3.org/2000/svg';
    const svg = document.createElementNS(svgNs, 'svg');
    svg.setAttribute('class', 'icon');
    svg.setAttribute('viewBox', '0 0 24 24');
    svg.setAttribute('aria-hidden', 'true');
    const circle = document.createElementNS(svgNs, 'circle');
    circle.setAttribute('cx', '11');
    circle.setAttribute('cy', '11');
    circle.setAttribute('r', '8');
    const path = document.createElementNS(svgNs, 'path');
    path.setAttribute('d', 'm21 21-4.3-4.3');
    svg.appendChild(circle);
    svg.appendChild(path);
    return svg;
  }

  private closeSuggestions_() {
    this.suggestions_.hidden = true;
    this.suggestions_.replaceChildren();
    this.input_.setAttribute('aria-expanded', 'false');
    this.selected_ = -1;
  }

  // Shortcuts ----------------------------------------------------------------

  private setUpShortcuts_() {
    const mostVisited = document.querySelector('cr-most-visited');
    if (!mostVisited) {
      return;
    }
    mostVisited.setAttribute('orbverse', '');
    mostVisited.singleRow = true;
    mostVisited.reflowOnOverflow = true;
    const layout = () => {
      // Six to a row, four in a small window (design/pictures/NewTab.png,
      // NewTabNarrow.png). The component fits N columns into N + 1 tiles.
      const room = Math.min(648, window.innerWidth - 48);
      const columns = window.innerWidth < 600 ?
          4 :
          Math.max(3, Math.min(SHORTCUT_COLUMNS,
                               Math.floor(room / SHORTCUT_COLUMN)));
      mostVisited.containerWidth = (columns + 1) * SHORTCUT_COLUMN;
    };
    layout();
    window.addEventListener('resize', layout);

    getElement('importButton').addEventListener('click', () => {
      this.handler_.openImport();
    });
    // First use (NewTabFirst.png): own shortcuts and none yet.
    const updateFirstRun = () => {
      const tiles = mostVisited.shadowRoot?.querySelectorAll('.tile') || [];
      getElement('firstRun').hidden = !this.shortcutsVisible_ ||
          !this.customLinks_ || tiles.length > 0;
    };
    const observer = new MutationObserver(updateFirstRun);
    if (mostVisited.shadowRoot) {
      observer.observe(mostVisited.shadowRoot, {childList: true, subtree: true});
    }
    this.updateFirstRun_ = updateFirstRun;
  }

  private updateFirstRun_: () => void = () => {};

  // Recently closed and saved tab groups ---------------------------------------

  private async refreshLists_() {
    const showClosed = readFlag('closed', true);
    const showGroups = readFlag('groups', true);
    const [{tabs}, {groups}] = await Promise.all([
      this.handler_.getRecentlyClosed(),
      this.handler_.getSavedGroups(),
    ]);
    this.renderClosed_(showClosed ? tabs : []);
    this.renderGroups_(showGroups ? groups : []);
    const closedHidden = getElement('closedSection').hidden;
    const groupsHidden = getElement('groupsSection').hidden;
    getElement('lists').hidden = closedHidden && groupsHidden;
  }

  private renderClosed_(tabs: OrbverseClosedTab[]) {
    const list = getElement('closedList');
    list.replaceChildren();
    for (const tab of tabs) {
      const row = document.createElement('button');
      row.className = 'list-row';
      row.appendChild(makeFavicon(tab.url));
      row.appendChild(makeText('title', tab.title || hostOf(tab.url)));
      row.appendChild(makeText('host', hostOf(tab.url)));
      row.addEventListener('click', () => {
        this.handler_.restoreClosedTab(tab.sessionId);
      });
      list.appendChild(row);
    }
    getElement('closedSection').hidden = tabs.length === 0;
  }

  private renderGroups_(groups: OrbverseSavedGroup[]) {
    const list = getElement('groupsList');
    list.replaceChildren();
    for (const group of groups) {
      const row = document.createElement('button');
      row.className = 'list-row';
      const name = makeText(
          'group-name', group.title || loadTimeData.getString('orbverseGroup'));
      name.dataset['color'] = String(group.color);
      row.appendChild(name);
      row.appendChild(makeText(
          'count',
          group.tabCount === 1 ?
              loadTimeData.getString('orbverseOneTab') :
              loadTimeData.getStringF('orbverseTabs', group.tabCount)));
      row.addEventListener('click', () => {
        this.handler_.openSavedGroup(group.id);
      });
      list.appendChild(row);
    }
    getElement('groupsSection').hidden = groups.length === 0;
  }

  // Customise ------------------------------------------------------------------

  private setUpCustomise_() {
    const button = getElement('customiseButton');
    const panel = getElement('customisePanel');
    button.addEventListener('click', () => {
      panel.hidden = !panel.hidden;
      button.setAttribute('aria-expanded', String(!panel.hidden));
    });
    document.addEventListener('keydown', e => {
      if (e.key === 'Escape' && !panel.hidden) {
        panel.hidden = true;
        button.setAttribute('aria-expanded', 'false');
        button.focus();
      }
    });
    document.addEventListener('mousedown', e => {
      const target = e.target as Node;
      if (!panel.hidden && !panel.contains(target) &&
          !button.contains(target)) {
        panel.hidden = true;
        button.setAttribute('aria-expanded', 'false');
      }
    });

    this.bindToggle_('logoToggle', 'logo');
    this.bindToggle_('searchToggle', 'search');
    this.bindToggle_('closedToggle', 'closed');
    this.bindToggle_('groupsToggle', 'groups');

    const shortcuts = getElement<CrToggleElement>('shortcutsToggle');
    shortcuts.addEventListener('change', () => {
      this.shortcutsVisible_ = shortcuts.checked;
      this.handler_.setShortcutsVisible(shortcuts.checked);
      this.applySwitches_();
    });
    getElement('kindOwn').addEventListener('click', () => {
      this.setCustomLinks_(true);
    });
    getElement('kindVisited').addEventListener('click', () => {
      this.setCustomLinks_(false);
    });
    this.handler_.getShortcutSettings().then(({visible, customLinks}) => {
      this.shortcutsVisible_ = visible;
      this.customLinks_ = customLinks;
      this.applySwitches_();
    });

    for (const swatch of document.querySelectorAll<HTMLElement>(
             '#backgrounds button.swatch')) {
      swatch.addEventListener('click', () => {
        this.setBackground_(swatch.dataset['background'] || 'none');
      });
    }
    const picker = getElement<HTMLInputElement>('ownPicture');
    picker.addEventListener('change', () => this.onPictureChosen_(picker));
  }

  private bindToggle_(id: string, name: string) {
    const toggle = getElement<CrToggleElement>(id);
    toggle.addEventListener('change', () => {
      writeFlag(name, toggle.checked);
      this.applySwitches_();
      if (name === 'closed' || name === 'groups') {
        this.refreshLists_();
      }
    });
  }

  private setCustomLinks_(enabled: boolean) {
    this.customLinks_ = enabled;
    this.handler_.setCustomLinksEnabled(enabled);
    this.applySwitches_();
  }

  private applySwitches_() {
    const logo = readFlag('logo', true);
    const search = readFlag('search', true);
    getElement('logo').hidden = !logo;
    getElement('searchBox').hidden = !search;
    getElement('shortcuts').hidden = !this.shortcutsVisible_;
    getElement<CrToggleElement>('logoToggle').checked = logo;
    getElement<CrToggleElement>('searchToggle').checked = search;
    getElement<CrToggleElement>('closedToggle').checked =
        readFlag('closed', true);
    getElement<CrToggleElement>('groupsToggle').checked =
        readFlag('groups', true);
    getElement<CrToggleElement>('shortcutsToggle').checked =
        this.shortcutsVisible_;
    getElement('kindRow').hidden = !this.shortcutsVisible_;
    getElement('kindOwn').setAttribute(
        'aria-checked', String(this.customLinks_));
    getElement('kindVisited').setAttribute(
        'aria-checked', String(!this.customLinks_));
    this.updateFirstRun_();
  }

  // Backgrounds ----------------------------------------------------------------

  private setBackground_(name: string) {
    window.localStorage.setItem(
        STORAGE_PREFIX + 'background',
        BACKGROUNDS.includes(name) ? name : 'none');
    this.applyBackground_();
  }

  private applyBackground_() {
    let name =
        window.localStorage.getItem(STORAGE_PREFIX + 'background') || 'none';
    const own = window.localStorage.getItem(STORAGE_PREFIX + 'picture');
    if (name === 'own' && !own) {
      name = 'none';
    }
    const html = document.documentElement;
    if (name === 'none') {
      html.removeAttribute('orbverse-picture');
    } else {
      html.setAttribute('orbverse-picture', name);
    }
    const backdrop = getElement('backdrop');
    backdrop.style.backgroundImage =
        name === 'own' && own ? `url("${own}")` : '';
    const ownSwatch = getElement('ownSwatch');
    ownSwatch.style.backgroundImage = own ? `url("${own}")` : '';
    for (const swatch of document.querySelectorAll<HTMLElement>(
             '#backgrounds .swatch')) {
      swatch.setAttribute(
          'aria-checked', String(swatch.dataset['background'] === name));
    }
  }

  private onPictureChosen_(picker: HTMLInputElement) {
    const file = picker.files && picker.files[0];
    picker.value = '';
    if (!file || !file.type.startsWith('image/')) {
      return;
    }
    const reader = new FileReader();
    reader.onload = () => {
      const image = new Image();
      image.onload = () => {
        const scale = Math.min(1, OWN_PICTURE_MAX_WIDTH / image.naturalWidth);
        const canvas = document.createElement('canvas');
        canvas.width = Math.round(image.naturalWidth * scale);
        canvas.height = Math.round(image.naturalHeight * scale);
        const context = canvas.getContext('2d');
        if (!context) {
          return;
        }
        context.drawImage(image, 0, 0, canvas.width, canvas.height);
        try {
          window.localStorage.setItem(
              STORAGE_PREFIX + 'picture',
              canvas.toDataURL('image/jpeg', 0.85));
        } catch {
          // Too large for the page's storage: keep what was there.
          return;
        }
        this.setBackground_('own');
      };
      image.src = String(reader.result);
    };
    reader.readAsDataURL(file);
  }
}
