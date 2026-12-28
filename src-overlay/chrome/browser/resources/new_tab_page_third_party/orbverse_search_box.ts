// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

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

// 'ai' opens Google's AI Mode; 'search' the default engine's results page.
export type SearchBoxMode = 'ai'|'search';

export interface SearchBoxSuggestion {
  // 'search': a suggested search (`text`); 'history': a page (`title`, `url`).
  kind: string;
  text: string;
  title: string;
  url: string;
}

// What the box needs from the page.
export interface SearchBoxDelegate {
  submit(query: string, mode: SearchBoxMode): void;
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
};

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
    bar.append(modes, this.send_);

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
    return row;
  }

  private close_() {
    this.list_.replaceChildren();
    this.host_.removeAttribute('open');
    this.field_.setAttribute('aria-expanded', 'false');
  }
}
