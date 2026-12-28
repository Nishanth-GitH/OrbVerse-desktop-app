// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The new tab page's search box (design/pictures/NewTab.png,
// NewTabTyping.png). Self-contained so it can be replaced by another design:
// it builds everything inside the element it is given, styles itself with
// orbverse_search_box.css, and talks to the browser only through the small
// SearchBoxDelegate contract below.

import {getFaviconForPageURL} from 'chrome://resources/js/icon.js';

// How a query is run. 'search' opens the default engine's results page; 'ai'
// opens the engine's AI answer page where it has one (Google AI Mode).
export type SearchBoxMode = 'search'|'ai';

export interface SearchBoxSuggestion {
  title: string;
  url: string;
}

// What the box needs from the page.
export interface SearchBoxDelegate {
  submit(query: string, mode: SearchBoxMode): void;
  openUrl(url: string): void;
  getSuggestions(query: string): Promise<SearchBoxSuggestion[]>;
}

export interface SearchBoxStrings {
  placeholder: string;
  searchRow: string;
}

const SVG_NS = 'http://www.w3.org/2000/svg';

function makeSearchIcon(size: number): SVGSVGElement {
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('class', 'search-icon');
  svg.setAttribute('width', String(size));
  svg.setAttribute('height', String(size));
  svg.setAttribute('viewBox', '0 0 24 24');
  svg.setAttribute('aria-hidden', 'true');
  const circle = document.createElementNS(SVG_NS, 'circle');
  circle.setAttribute('cx', '11');
  circle.setAttribute('cy', '11');
  circle.setAttribute('r', '8');
  const path = document.createElementNS(SVG_NS, 'path');
  path.setAttribute('d', 'm21 21-4.3-4.3');
  svg.appendChild(circle);
  svg.appendChild(path);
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
  private delegate_: SearchBoxDelegate;
  private strings_: SearchBoxStrings;
  private input_: HTMLInputElement;
  private list_: HTMLElement;
  private rows_: SearchBoxSuggestion[] = [];
  private selected_: number = -1;
  private query_: string = '';

  constructor(
      host: HTMLElement, delegate: SearchBoxDelegate,
      strings: SearchBoxStrings) {
    this.delegate_ = delegate;
    this.strings_ = strings;

    const field = document.createElement('div');
    field.id = 'searchField';
    field.appendChild(makeSearchIcon(18));
    this.input_ = document.createElement('input');
    this.input_.id = 'searchInput';
    this.input_.type = 'search';
    this.input_.autocomplete = 'off';
    this.input_.spellcheck = false;
    this.input_.placeholder = strings.placeholder;
    this.input_.setAttribute('aria-label', strings.placeholder);
    this.input_.setAttribute('role', 'combobox');
    this.input_.setAttribute('aria-expanded', 'false');
    this.input_.setAttribute('aria-controls', 'suggestions');
    this.input_.setAttribute('aria-autocomplete', 'list');
    field.appendChild(this.input_);

    this.list_ = document.createElement('div');
    this.list_.id = 'suggestions';
    this.list_.setAttribute('role', 'listbox');
    this.list_.hidden = true;

    host.replaceChildren(field, this.list_);

    this.input_.addEventListener('input', () => this.onInput_());
    this.input_.addEventListener('keydown', e => this.onKeydown_(e));
    this.input_.addEventListener('blur', () => {
      // Let a click on a suggestion land first.
      setTimeout(() => this.close_(), 150);
    });
  }

  focus() {
    this.input_.focus();
  }

  private async onInput_() {
    const query = this.input_.value.trim();
    this.query_ = query;
    if (!query) {
      this.close_();
      return;
    }
    const rows = await this.delegate_.getSuggestions(query);
    if (query !== this.query_) {
      return;
    }
    this.rows_ = rows;
    this.selected_ = -1;
    this.render_();
  }

  private onKeydown_(e: KeyboardEvent) {
    const count = this.rows_.length + (this.query_ ? 1 : 0);
    if (e.key === 'ArrowDown' && count > 0) {
      e.preventDefault();
      this.selected_ = (this.selected_ + 1) % count;
      this.render_();
    } else if (e.key === 'ArrowUp' && count > 0) {
      e.preventDefault();
      this.selected_ = this.selected_ <= 0 ? count - 1 : this.selected_ - 1;
      this.render_();
    } else if (e.key === 'Enter') {
      e.preventDefault();
      this.run_();
    } else if (e.key === 'Escape') {
      this.input_.value = '';
      this.query_ = '';
      this.close_();
    }
  }

  private run_() {
    // Row 0 is "Search", then the pages from history.
    const row = this.selected_ > 0 ? this.rows_[this.selected_ - 1] : undefined;
    if (row) {
      this.delegate_.openUrl(row.url);
    } else if (this.input_.value.trim()) {
      this.delegate_.submit(this.input_.value, 'search');
    }
  }

  private render_() {
    this.list_.replaceChildren();
    if (!this.query_) {
      this.close_();
      return;
    }
    this.list_.appendChild(this.makeRow_(0, null));
    this.rows_.forEach((row, index) => {
      this.list_.appendChild(this.makeRow_(index + 1, row));
    });
    this.list_.hidden = false;
    this.input_.setAttribute('aria-expanded', 'true');
  }

  private makeRow_(index: number, row: SearchBoxSuggestion|null):
      HTMLButtonElement {
    const button = document.createElement('button');
    button.className = 'suggestion';
    button.tabIndex = -1;
    button.setAttribute('role', 'option');
    button.setAttribute(
        'aria-selected', index === this.selected_ ? 'true' : 'false');
    if (row) {
      const icon = document.createElement('span');
      icon.className = 'favicon';
      icon.setAttribute('aria-hidden', 'true');
      icon.style.backgroundImage = getFaviconForPageURL(row.url, false);
      button.appendChild(icon);
      button.appendChild(makeText('title', row.title || hostOf(row.url)));
      button.appendChild(makeText('host', hostOf(row.url)));
    } else {
      button.appendChild(makeSearchIcon(16));
      button.appendChild(makeText('title', this.query_));
      button.appendChild(makeText('host', ''));
      button.appendChild(makeText('kind', this.strings_.searchRow));
    }
    button.addEventListener('mousedown', e => e.preventDefault());
    button.addEventListener('click', () => {
      this.selected_ = index;
      this.run_();
    });
    return button;
  }

  private close_() {
    this.list_.hidden = true;
    this.list_.replaceChildren();
    this.input_.setAttribute('aria-expanded', 'false');
    this.selected_ = -1;
  }
}
