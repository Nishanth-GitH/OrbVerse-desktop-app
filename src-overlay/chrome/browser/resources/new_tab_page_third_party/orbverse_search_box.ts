// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// The new tab page's prompt box (docs/NTP-PROMPT-BOX.md, approved
// 2026-12-28; design/pictures-new/NtpPrompt_idle_dark.png,
// NtpPrompt_typing_dark.png, NtpPrompt_idle_light.png). Self-contained: it
// builds everything inside the element it is given, styles itself with
// orbverse_search_box.css, and talks to the browser only through the
// SearchBoxDelegate contract below, so it can be replaced without touching
// the rest of the page.
//
// A multi-line "Ask anything" field (grows up to four lines), the chips
// AI Mode | Search (AI Mode first and default), a round send button. Typing
// opens a list attached under the box: first "Ask AI Mode: <text>" (or
// "Search Google: <text>"), then search suggestions and history matches
// from Chromium's autocomplete. Up/Down/Enter/Escape move through it.
//
// A round "+" button before the chips opens a small menu (docs/NTP-PROMPT-
// BOX.md "+ menu", design/pictures-new/NtpPrompt_plus_dark.png) whose items
// hand off to Google's own pages in this tab; the browser builds the
// addresses, the box only says which item was picked.

// 'ai' opens Google's AI Mode; 'search' the default engine's results page.
export type SearchBoxMode = 'ai'|'search';

export interface SearchBoxSuggestion {
  // 'search': a suggested search (`text`); 'history': a page (`title`, `url`).
  kind: string;
  text: string;
  title: string;
  url: string;
}

// Items of the "+" menu: Add images (Google Lens), Add files (AI Mode),
// Create images and Canvas (Gemini).
export type SearchBoxTool = 'addImages'|'addFiles'|'createImages'|'canvas';

// What the box needs from the page.
export interface SearchBoxDelegate {
  submit(query: string, mode: SearchBoxMode): void;
  // A "+" menu item; `query` is what is typed (may be empty).
  openTool(tool: SearchBoxTool, query: string): void;
  openUrl(url: string): void;
  queryAutocomplete(query: string): void;
  stopAutocomplete(): void;
}

export interface SearchBoxStrings {
  placeholder: string;
  modes: string;
  modeAi: string;
  modeSearch: string;
  askAi: string;
  // "Search Google:", with the default engine's name already in.
  searchWith: string;
  enter: string;
  history: string;
  send: string;
  // The "+" button and its menu.
  plus: string;
  addImages: string;
  addFiles: string;
  createImages: string;
  canvas: string;
}

// The field grows with its text up to this height (four 24 px lines).
const MAX_FIELD_HEIGHT = 96;

const SVG_NS = 'http://www.w3.org/2000/svg';

// Lucide icons, 16 px, stroke 1.5 (docs/DESIGN.md "Icons").
const ICONS: {[name: string]: string[]} = {
  'sparkle': [
    'M11.017 2.814a1 1 0 0 1 1.966 0l1.051 5.558a2 2 0 0 0 1.594 1.594' +
        'l5.558 1.051a1 1 0 0 1 0 1.966l-5.558 1.051a2 2 0 0 0-1.594 1.594' +
        'l-1.051 5.558a1 1 0 0 1-1.966 0l-1.051-5.558a2 2 0 0 0-1.594-1.594' +
        'l-5.558-1.051a1 1 0 0 1 0-1.966l5.558-1.051a2 2 0 0 0 1.594-1.594z',
  ],
  'search': ['m21 21-4.34-4.34', 'M11 3a8 8 0 1 0 0 16 8 8 0 0 0 0-16'],
  'arrow-up': ['m5 12 7-7 7 7', 'M12 19V5'],
  'history': [
    'M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8',
    'M3 3v5h5',
    'M12 7v5l4 2',
  ],
  'plus': ['M5 12h14', 'M12 5v14'],
  'image-plus': [
    'M16 5h6',
    'M19 2v6',
    'M21 11.5V19a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h7.5',
    'm21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21',
    'M9 7a2 2 0 1 0 0 4 2 2 0 0 0 0-4',
  ],
  'paperclip': [
    'm16 6-8.414 8.586a2 2 0 0 0 2.829 2.829l8.414-8.586a4 4 0 1 0-5.657' +
        '-5.657l-8.379 8.551a6 6 0 1 0 8.485 8.485l8.379-8.551',
  ],
  'palette': [
    'M12 22a1 1 0 0 1 0-20 10 9 0 0 1 10 9 5 5 0 0 1-5 5h-2.25a1.75 1.75' +
        ' 0 0 0-1.4 2.8l.3.4a1.75 1.75 0 0 1-1.4 2.8z',
    'M13.5 6.5a.5.5 0 1 0 0-1 .5.5 0 0 0 0 1',
    'M17.5 10.5a.5.5 0 1 0 0-1 .5.5 0 0 0 0 1',
    'M6.5 12.5a.5.5 0 1 0 0-1 .5.5 0 0 0 0 1',
    'M8.5 7.5a.5.5 0 1 0 0-1 .5.5 0 0 0 0 1',
  ],
  'file-pen-line': [
    'M14.364 13.634a2 2 0 0 0-.506.854l-.837 2.87a.5.5 0 0 0 .62.62l2.87' +
        '-.837a2 2 0 0 0 .854-.506l4.013-4.009a1 1 0 0 0-3.004-3.004z',
    'M14.487 7.858A1 1 0 0 1 14 7V2',
    'M20 19.645V20a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h8a2.4 2.4' +
        ' 0 0 1 1.704.706l2.516 2.516',
    'M8 18h1',
  ],
};

// The "+" menu: two groups (adding to a question, making something), as in
// NtpPrompt_plus_dark.png.
const TOOL_GROUPS: Array<Array<{tool: SearchBoxTool, icon: string}>> = [
  [
    {tool: 'addImages', icon: 'image-plus'},
    {tool: 'addFiles', icon: 'paperclip'},
  ],
  [
    {tool: 'createImages', icon: 'palette'},
    {tool: 'canvas', icon: 'file-pen-line'},
  ],
];

function makeIcon(name: string, size: number): SVGSVGElement {
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('class', 'prompt-icon');
  svg.setAttribute('width', String(size));
  svg.setAttribute('height', String(size));
  svg.setAttribute('viewBox', '0 0 24 24');
  svg.setAttribute('aria-hidden', 'true');
  for (const d of ICONS[name] || []) {
    const path = document.createElementNS(SVG_NS, 'path');
    path.setAttribute('d', d);
    svg.appendChild(path);
  }
  return svg;
}

function makeText(className: string, text: string): HTMLSpanElement {
  const span = document.createElement('span');
  span.className = className;
  span.textContent = text;
  return span;
}

function hostOf(url: string): string {
  try {
    return new URL(url).hostname.replace(/^www\./, '');
  } catch {
    return '';
  }
}

export class OrbverseSearchBox {
  private host_: HTMLElement;
  private delegate_: SearchBoxDelegate;
  private strings_: SearchBoxStrings;
  private field_: HTMLTextAreaElement;
  private aiChip_: HTMLButtonElement;
  private searchChip_: HTMLButtonElement;
  private send_: HTMLButtonElement;
  private list_: HTMLElement;
  private plus_: HTMLButtonElement;
  private menu_: HTMLElement;
  private menuItems_: HTMLButtonElement[] = [];
  private mode_: SearchBoxMode = 'ai';
  private rows_: SearchBoxSuggestion[] = [];
  private selected_: number = 0;
  private query_: string = '';

  constructor(
      host: HTMLElement, delegate: SearchBoxDelegate,
      strings: SearchBoxStrings) {
    this.host_ = host;
    this.delegate_ = delegate;
    this.strings_ = strings;

    const box = document.createElement('div');
    box.className = 'prompt-box';

    this.field_ = document.createElement('textarea');
    this.field_.className = 'prompt-field';
    this.field_.rows = 1;
    this.field_.spellcheck = false;
    this.field_.placeholder = strings.placeholder;
    this.field_.setAttribute('aria-label', strings.placeholder);
    this.field_.setAttribute('role', 'combobox');
    this.field_.setAttribute('aria-expanded', 'false');
    this.field_.setAttribute('aria-controls', 'promptList');
    this.field_.setAttribute('aria-autocomplete', 'list');

    const bar = document.createElement('div');
    bar.className = 'prompt-bar';
    const modes = document.createElement('div');
    modes.className = 'prompt-modes';
    modes.setAttribute('role', 'radiogroup');
    modes.setAttribute('aria-label', strings.modes);
    this.aiChip_ = this.makeChip_('sparkle', strings.modeAi, 'ai');
    this.searchChip_ = this.makeChip_('search', strings.modeSearch, 'search');
    modes.append(this.aiChip_, this.searchChip_);
    this.send_ = document.createElement('button');
    this.send_.className = 'prompt-send';
    this.send_.setAttribute('aria-label', strings.send);
    this.send_.title = strings.send;
    this.send_.appendChild(makeIcon('arrow-up', 16));
    this.plus_ = document.createElement('button');
    this.plus_.className = 'prompt-plus';
    this.plus_.setAttribute('aria-label', strings.plus);
    this.plus_.title = strings.plus;
    this.plus_.setAttribute('aria-haspopup', 'menu');
    this.plus_.setAttribute('aria-expanded', 'false');
    this.plus_.setAttribute('aria-controls', 'promptMenu');
    this.plus_.appendChild(makeIcon('plus', 16));
    this.menu_ = this.makeMenu_();
    const start = document.createElement('div');
    start.className = 'prompt-start';
    start.append(this.plus_, modes, this.menu_);
    bar.append(start, this.send_);

    this.list_ = document.createElement('div');
    this.list_.id = 'promptList';
    this.list_.className = 'prompt-list';
    this.list_.setAttribute('role', 'listbox');

    box.append(this.field_, bar, this.list_);
    host.replaceChildren(box);

    this.field_.addEventListener('input', () => this.onInput_());
    this.field_.addEventListener('keydown', e => this.onKeydown_(e));
    this.field_.addEventListener('blur', () => {
      // Let a click on a row land first.
      setTimeout(() => {
        if (!this.host_.contains(document.activeElement)) {
          this.close_();
        }
      }, 150);
    });
    this.field_.addEventListener('focus', () => {
      if (this.query_) {
        this.render_();
      }
    });
    this.send_.addEventListener('click', () => this.submitTyped_());
    this.plus_.addEventListener('click', () => {
      if (this.isMenuOpen_()) {
        this.closeMenu_(true);
      } else {
        this.openMenu_(0);
      }
    });
    this.plus_.addEventListener('keydown', e => {
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
        e.preventDefault();
        this.openMenu_(e.key === 'ArrowDown' ? 0 : this.menuItems_.length - 1);
      } else if (e.key === 'Escape' && this.isMenuOpen_()) {
        e.preventDefault();
        this.closeMenu_(true);
      }
    });
    // Click outside closes the menu; focus stays where the click put it.
    document.addEventListener('pointerdown', e => {
      const target = e.target as Node | null;
      if (this.isMenuOpen_() && target && !this.menu_.contains(target) &&
          !this.plus_.contains(target)) {
        this.closeMenu_(false);
      }
    });
    this.updateChips_();
    this.updateSend_();
  }

  focus() {
    this.field_.focus();
  }

  // Autocomplete results from the browser; stale ones are ignored.
  setSuggestions(query: string, rows: SearchBoxSuggestion[]) {
    if (query !== this.query_) {
      return;
    }
    this.rows_ = rows;
    if (this.selected_ > rows.length) {
      this.selected_ = 0;
    }
    this.render_();
  }

  // The default engine's "Search <name>:" first row, once it is known.
  setSearchWith(text: string) {
    this.strings_.searchWith = text;
    this.render_();
  }

  private makeMenu_(): HTMLElement {
    const menu = document.createElement('div');
    menu.id = 'promptMenu';
    menu.className = 'prompt-menu';
    menu.setAttribute('role', 'menu');
    menu.setAttribute('aria-label', this.strings_.plus);
    for (const items of TOOL_GROUPS) {
      const group = document.createElement('div');
      group.className = 'prompt-menu-group';
      group.setAttribute('role', 'group');
      for (const {tool, icon} of items) {
        const item = document.createElement('button');
        item.className = 'prompt-menu-item';
        item.tabIndex = -1;
        item.setAttribute('role', 'menuitem');
        item.append(makeIcon(icon, 16), makeText('label', this.strings_[tool]));
        // One highlighted item: the pointer moves focus, as the arrow keys
        // do, and only the focused item is highlighted.
        item.addEventListener('pointermove', () => {
          if (document.activeElement !== item) {
            item.focus();
          }
        });
        item.addEventListener('click', () => {
          this.closeMenu_(true);
          this.delegate_.openTool(tool, this.field_.value.trim());
        });
        this.menuItems_.push(item);
        group.appendChild(item);
      }
      menu.appendChild(group);
    }
    menu.addEventListener('keydown', e => this.onMenuKeydown_(e));
    // Tabbing (or anything else) out of the menu closes it.
    menu.addEventListener('focusout', e => {
      const next = e.relatedTarget as Node | null;
      if (this.isMenuOpen_() && next && !menu.contains(next) &&
          next !== this.plus_) {
        this.closeMenu_(false);
      }
    });
    return menu;
  }

  private isMenuOpen_(): boolean {
    return this.menu_.hasAttribute('open');
  }

  private openMenu_(focusIndex: number) {
    // The suggestion list and the menu never show together.
    this.close_();
    this.menu_.setAttribute('open', '');
    this.plus_.setAttribute('aria-expanded', 'true');
    this.focusMenuItem_(focusIndex);
  }

  private closeMenu_(refocusPlus: boolean) {
    this.menu_.removeAttribute('open');
    this.plus_.setAttribute('aria-expanded', 'false');
    if (refocusPlus) {
      this.plus_.focus();
    }
  }

  private focusMenuItem_(index: number) {
    const count = this.menuItems_.length;
    this.menuItems_[(index + count) % count]?.focus();
  }

  private onMenuKeydown_(e: KeyboardEvent) {
    const current =
        this.menuItems_.indexOf(document.activeElement as HTMLButtonElement);
    if (e.key === 'ArrowDown') {
      this.focusMenuItem_(current + 1);
    } else if (e.key === 'ArrowUp') {
      this.focusMenuItem_(current < 0 ? -1 : current - 1);
    } else if (e.key === 'Home') {
      this.focusMenuItem_(0);
    } else if (e.key === 'End') {
      this.focusMenuItem_(-1);
    } else if (e.key === 'Escape') {
      this.closeMenu_(true);
    } else {
      return;
    }
    e.preventDefault();
    e.stopPropagation();
  }

  private makeChip_(icon: string, label: string, mode: SearchBoxMode):
      HTMLButtonElement {
    const chip = document.createElement('button');
    chip.className = 'prompt-chip';
    chip.setAttribute('role', 'radio');
    chip.append(makeIcon(icon, 16), makeText('label', label));
    chip.addEventListener('mousedown', e => e.preventDefault());
    chip.addEventListener('click', () => {
      this.mode_ = mode;
      this.updateChips_();
      this.render_();
      this.field_.focus();
    });
    return chip;
  }

  private updateChips_() {
    this.aiChip_.setAttribute('aria-checked', String(this.mode_ === 'ai'));
    this.searchChip_.setAttribute(
        'aria-checked', String(this.mode_ === 'search'));
  }

  private updateSend_() {
    this.send_.disabled = !this.field_.value.trim();
  }

  private resizeField_() {
    this.field_.style.height = 'auto';
    this.field_.style.height =
        `${Math.min(this.field_.scrollHeight, MAX_FIELD_HEIGHT)}px`;
  }

  private onInput_() {
    this.resizeField_();
    this.updateSend_();
    const query = this.field_.value.trim();
    this.query_ = query;
    this.selected_ = 0;
    if (!query) {
      this.rows_ = [];
      this.delegate_.stopAutocomplete();
      this.close_();
      return;
    }
    this.render_();
    this.delegate_.queryAutocomplete(query);
  }

  private onKeydown_(e: KeyboardEvent) {
    const count = this.query_ ? this.rows_.length + 1 : 0;
    if (e.key === 'ArrowDown' && count > 0) {
      e.preventDefault();
      this.selected_ = (this.selected_ + 1) % count;
      this.render_();
    } else if (e.key === 'ArrowUp' && count > 0) {
      e.preventDefault();
      this.selected_ = this.selected_ <= 0 ? count - 1 : this.selected_ - 1;
      this.render_();
    } else if (e.key === 'Enter' && !e.shiftKey && !e.isComposing) {
      e.preventDefault();
      this.runRow_(this.selected_);
    } else if (e.key === 'Escape' && this.isOpen_()) {
      e.preventDefault();
      this.close_();
    }
  }

  private submitTyped_() {
    const query = this.field_.value.trim();
    if (query) {
      this.delegate_.submit(query, this.mode_);
    }
  }

  // Row 0 runs what was typed in the current mode; then suggestions.
  private runRow_(index: number) {
    const row = index > 0 ? this.rows_[index - 1] : undefined;
    if (!row) {
      this.submitTyped_();
    } else if (row.kind === 'history') {
      this.delegate_.openUrl(row.url);
    } else {
      this.delegate_.submit(row.text, this.mode_);
    }
  }

  private isOpen_(): boolean {
    return this.host_.hasAttribute('open');
  }

  private render_() {
    this.list_.replaceChildren();
    if (!this.query_ || document.activeElement !== this.field_) {
      if (!this.query_) {
        this.close_();
      }
      return;
    }
    const first = this.mode_ === 'ai' ? this.strings_.askAi :
                                        this.strings_.searchWith;
    this.list_.appendChild(this.makeRow_(
        0, this.mode_ === 'ai' ? 'sparkle' : 'search', first, this.query_,
        this.strings_.enter));
    this.rows_.forEach((row, index) => {
      if (row.kind === 'history') {
        const host = hostOf(row.url);
        this.list_.appendChild(this.makeRow_(
            index + 1, 'history', '',
            row.title ? `${host} — ${row.title}` : host,
            this.strings_.history));
      } else {
        this.list_.appendChild(
            this.makeRow_(index + 1, 'search', '', row.text, ''));
      }
    });
    this.host_.setAttribute('open', '');
    this.field_.setAttribute('aria-expanded', 'true');
  }

  private makeRow_(
      index: number, icon: string, lead: string, text: string,
      hint: string): HTMLButtonElement {
    const row = document.createElement('button');
    row.className = 'prompt-row';
    row.tabIndex = -1;
    row.setAttribute('role', 'option');
    const selected = index === this.selected_;
    row.setAttribute('aria-selected', String(selected));
    row.appendChild(makeIcon(icon, 16));
    const words = document.createElement('span');
    words.className = 'words';
    if (lead) {
      words.appendChild(makeText('lead', `${lead} `));
    }
    words.appendChild(makeText('text', text));
    row.appendChild(words);
    if (hint && (index > 0 || selected)) {
      row.appendChild(makeText('hint', hint));
    }
    row.addEventListener('mousedown', e => e.preventDefault());
    row.addEventListener('click', () => this.runRow_(index));
    // One highlighted row: the pointer moves the selection, as the arrow keys
    // do (no separate hover highlight).
    row.addEventListener('pointermove', () => {
      if (this.selected_ !== index) {
        this.selected_ = index;
        this.updateSelection_();
      }
    });
    return row;
  }

  private updateSelection_() {
    this.list_.querySelectorAll<HTMLElement>('.prompt-row')
        .forEach((row, i) => {
          row.setAttribute('aria-selected', String(i === this.selected_));
        });
  }

  private close_() {
    this.list_.replaceChildren();
    this.host_.removeAttribute('open');
    this.field_.setAttribute('aria-expanded', 'false');
  }
}
