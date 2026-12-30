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
// BOX.md "+ menu", design/pictures-new/NtpPrompt_plus_dark.png). Picking an
// item switches the box into a mode (docs/NTP-PROMPT-BOX.md "Modes", mock-ups
// NtpPrompt_mode_{image,file,create,canvas}_dark.png): an accent chip with
// the mode's name and an x replaces AI Mode | Search, the placeholder and a
// hint line under the box change, and Image / File show the picked picture
// or file above the text. Enter (or send) hands the prompt off to the mode's
// Google page; the browser builds the addresses, the box only says which
// mode and what is typed. The x, Esc, or Backspace in an empty field leave
// the mode and bring back AI Mode | Search as they were.

// 'ai' opens Google's AI Mode; 'search' the default engine's results page.
export type SearchBoxMode = 'ai'|'search';

export interface SearchBoxSuggestion {
  // 'search': a suggested search (`text`); 'history': a page (`title`, `url`).
  kind: string;
  text: string;
  title: string;
  url: string;
}

// Items of the "+" menu, and the box's modes: Add images (Image mode, Google
// Lens), Add files (File mode, AI Mode), Create images and Canvas (Gemini).
export type SearchBoxTool = 'addImages'|'addFiles'|'createImages'|'canvas';

// What the box needs from the page.
export interface SearchBoxDelegate {
  submit(query: string, mode: SearchBoxMode): void;
  // Hands a mode off to its Google page; `query` is what is typed (may be
  // empty).
  openTool(tool: SearchBoxTool, query: string): void;
  // Image mode: sends the picture (a data: URL, kept only in this page's
  // memory) and the question to Google Lens. Resolves to false when it could
  // not be sent; the box then says so and opens Lens without it.
  searchImage(image: string, query: string): Promise<boolean>;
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
  // Modes: the chip's name, the x's label ("Leave $1"), the hint under the
  // box and the placeholder.
  modeImage: string;
  modeFile: string;
  modeCreate: string;
  modeCanvas: string;
  modeClose: string;
  hintImage: string;
  hintFile: string;
  hintCreate: string;
  hintCanvas: string;
  placeholderImage: string;
  placeholderFile: string;
  placeholderCreate: string;
  placeholderCanvas: string;
  removeAttachment: string;
  lensFallback: string;
}

// The field grows with its text up to this height (four 24 px lines).
const MAX_FIELD_HEIGHT = 96;
// How long the "Couldn't send the image" line shows before Lens opens.
const LENS_FALLBACK_DELAY_MS = 1600;
// A hand-off normally replaces this page; if it does not (blocked, or the
// person comes back), the send button works again after this long.
const SENDING_RESET_MS = 4000;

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
  'x': ['M18 6 6 18', 'm6 6 12 12'],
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

// Each mode: the "+" item's icon (also on the chip) and its words.
interface ToolMode {
  icon: string;
  label: keyof SearchBoxStrings;
  placeholder: keyof SearchBoxStrings;
  hint: keyof SearchBoxStrings;
}

const TOOL_MODES: Record<SearchBoxTool, ToolMode> = {
  addImages: {
    icon: 'image-plus',
    label: 'modeImage',
    placeholder: 'placeholderImage',
    hint: 'hintImage',
  },
  addFiles: {
    icon: 'paperclip',
    label: 'modeFile',
    placeholder: 'placeholderFile',
    hint: 'hintFile',
  },
  createImages: {
    icon: 'palette',
    label: 'modeCreate',
    placeholder: 'placeholderCreate',
    hint: 'hintCreate',
  },
  canvas: {
    icon: 'file-pen-line',
    label: 'modeCanvas',
    placeholder: 'placeholderCanvas',
    hint: 'hintCanvas',
  },
};

// A file picked in File mode: only its name, type and size are read, to show
// the card; its contents are never read or sent (Google's page takes the
// file itself).
interface PickedFile {
  name: string;
  type: string;
  size: number;
}

// "PDF", from the name's extension (or the MIME subtype).
function fileKind(file: PickedFile): string {
  const dot = file.name.lastIndexOf('.');
  if (dot > 0 && dot < file.name.length - 1) {
    return file.name.slice(dot + 1).toUpperCase();
  }
  const slash = file.type.indexOf('/');
  return slash > 0 ? file.type.slice(slash + 1).toUpperCase() : '';
}

// "1.2 MB" (1024-based, as Chromium's downloads show sizes).
function fileSize(bytes: number): string {
  if (bytes < 1024) {
    return `${bytes} B`;
  }
  if (bytes < 1024 * 1024) {
    return `${Math.round(bytes / 1024)} KB`;
  }
  return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
}

function hasFiles(e: DragEvent): boolean {
  return !!e.dataTransfer && Array.from(e.dataTransfer.types).includes('Files');
}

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
  private box_: HTMLElement;
  private field_: HTMLTextAreaElement;
  private modes_: HTMLElement;
  private aiChip_: HTMLButtonElement;
  private searchChip_: HTMLButtonElement;
  // Modes: the accent chip, the picture or file above the text, the hint
  // line under the box and the hidden file picker.
  private toolChip_: HTMLElement;
  private toolIcon_: HTMLElement;
  private toolLabel_: HTMLElement;
  private toolClose_: HTMLButtonElement;
  private attachments_: HTMLElement;
  private hint_: HTMLElement;
  private picker_: HTMLInputElement;
  private tool_: SearchBoxTool|null = null;
  // Image mode's picture as a data: URL, only in this page's memory.
  private image_: string = '';
  private file_: PickedFile|null = null;
  // Set while a hand-off is under way, so Enter does not send twice.
  private sending_: boolean = false;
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
    this.box_ = box;

    this.attachments_ = document.createElement('div');
    this.attachments_.className = 'prompt-attachments';
    this.attachments_.hidden = true;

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
    this.modes_ = modes;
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
    this.toolChip_ = document.createElement('div');
    this.toolChip_.className = 'prompt-tool';
    this.toolChip_.hidden = true;
    this.toolIcon_ = document.createElement('span');
    this.toolIcon_.className = 'prompt-tool-icon';
    this.toolLabel_ = makeText('label', '');
    this.toolClose_ = document.createElement('button');
    this.toolClose_.className = 'prompt-tool-close';
    this.toolClose_.appendChild(makeIcon('x', 14));
    this.toolClose_.addEventListener('mousedown', e => e.preventDefault());
    this.toolClose_.addEventListener('click', () => this.leaveTool_());
    this.toolChip_.append(this.toolIcon_, this.toolLabel_, this.toolClose_);
    const start = document.createElement('div');
    start.className = 'prompt-start';
    start.append(this.plus_, modes, this.toolChip_, this.menu_);
    bar.append(start, this.send_);

    this.hint_ = document.createElement('div');
    this.hint_.className = 'prompt-hint';
    this.hint_.id = 'promptHint';
    this.hint_.hidden = true;
    this.hint_.setAttribute('aria-live', 'polite');

    this.picker_ = document.createElement('input');
    this.picker_.type = 'file';
    this.picker_.hidden = true;
    this.picker_.addEventListener('change', () => this.onPicked_());

    this.list_ = document.createElement('div');
    this.list_.id = 'promptList';
    this.list_.className = 'prompt-list';
    this.list_.setAttribute('role', 'listbox');

    box.append(
        this.attachments_, this.field_, bar, this.hint_, this.list_,
        this.picker_);
    host.replaceChildren(box);

    this.field_.addEventListener('input', () => this.onInput_());
    this.field_.addEventListener('keydown', e => this.onKeydown_(e));
    // A picture pasted into the field, or a picture or file dropped on the
    // box, switches to Image or File mode with it.
    this.field_.addEventListener('paste', e => this.onPaste_(e));
    box.addEventListener('dragover', e => {
      if (hasFiles(e)) {
        e.preventDefault();
        box.setAttribute('drop-target', '');
      }
    });
    box.addEventListener('dragleave', e => {
      const next = e.relatedTarget as Node | null;
      if (!next || !box.contains(next)) {
        box.removeAttribute('drop-target');
      }
    });
    box.addEventListener('drop', e => this.onDrop_(e));
    this.field_.addEventListener('blur', () => {
      // Let a click on a row land first.
      setTimeout(() => {
        if (!this.host_.contains(document.activeElement)) {
          this.close_();
        }
      }, 150);
    });
    this.field_.addEventListener('focus', () => {
      if (this.query_ && !this.tool_) {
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
          this.closeMenu_(false);
          this.enterTool_(tool);
          // Add images / Add files open the system file picker at once (the
          // click is the user gesture it needs); cancelling it keeps the
          // mode, and a picture can still be pasted or dropped.
          if (tool === 'addImages' || tool === 'addFiles') {
            this.openPicker_(tool);
          }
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
    // Text, or a picture or file to send.
    const attached = (this.tool_ === 'addImages' && !!this.image_) ||
        (this.tool_ === 'addFiles' && !!this.file_);
    this.send_.disabled =
        this.sending_ || (!this.field_.value.trim() && !attached);
  }

  // Switches the box into a mode (picked from "+", or by pasting or dropping
  // a picture or file). Another mode's picture or file is dropped.
  private enterTool_(tool: SearchBoxTool) {
    if (this.tool_ !== tool) {
      this.clearAttachments_();
    }
    this.tool_ = tool;
    // Modes hand off on Enter; no suggestion list while one is on.
    this.close_();
    this.delegate_.stopAutocomplete();
    const info = TOOL_MODES[tool];
    const label = this.strings_[info.label];
    this.toolIcon_.replaceChildren(makeIcon(info.icon, 16));
    this.toolLabel_.textContent = label;
    const close = this.strings_.modeClose.replace('$1', label);
    this.toolClose_.setAttribute('aria-label', close);
    this.toolClose_.title = close;
    this.toolChip_.hidden = false;
    this.modes_.hidden = true;
    this.field_.placeholder = this.strings_[info.placeholder];
    this.field_.setAttribute('aria-label', this.field_.placeholder);
    this.field_.setAttribute('aria-describedby', 'promptHint');
    this.hint_.textContent = this.strings_[info.hint];
    this.hint_.hidden = false;
    this.box_.setAttribute('tool', tool);
    this.updateSend_();
    this.field_.focus();
  }

  // Back to AI Mode | Search as they were; what is typed stays.
  private leaveTool_() {
    if (!this.tool_) {
      return;
    }
    this.tool_ = null;
    this.sending_ = false;
    this.clearAttachments_();
    this.toolChip_.hidden = true;
    this.modes_.hidden = false;
    this.field_.placeholder = this.strings_.placeholder;
    this.field_.setAttribute('aria-label', this.strings_.placeholder);
    this.field_.removeAttribute('aria-describedby');
    this.hint_.hidden = true;
    this.hint_.textContent = '';
    this.box_.removeAttribute('tool');
    this.updateSend_();
    this.field_.focus();
    if (this.query_) {
      this.delegate_.queryAutocomplete(this.query_);
      this.render_();
    }
  }

  private openPicker_(tool: SearchBoxTool) {
    this.picker_.accept = tool === 'addImages' ? 'image/*' : '';
    this.picker_.value = '';
    this.picker_.click();
  }

  private onPicked_() {
    const file = this.picker_.files && this.picker_.files[0];
    this.picker_.value = '';
    if (file) {
      this.attach_(file);
    }
  }

  private onPaste_(e: ClipboardEvent) {
    const files = e.clipboardData ? Array.from(e.clipboardData.files) : [];
    const image = files.find(file => file.type.startsWith('image/'));
    if (image) {
      e.preventDefault();
      this.attach_(image);
    }
  }

  private onDrop_(e: DragEvent) {
    this.box_.removeAttribute('drop-target');
    const files = e.dataTransfer ? Array.from(e.dataTransfer.files) : [];
    const file = files[0];
    if (!file) {
      return;
    }
    e.preventDefault();
    this.attach_(file);
  }

  // A picture goes to Image mode (read into memory to show and, after
  // Enter, send); anything else to File mode (only name, type and size).
  private attach_(file: File) {
    if (file.type.startsWith('image/') && this.tool_ !== 'addFiles') {
      if (this.tool_ !== 'addImages') {
        this.enterTool_('addImages');
      }
      const reader = new FileReader();
      reader.onload = () => {
        if (this.tool_ === 'addImages' && typeof reader.result === 'string') {
          this.image_ = reader.result;
          this.renderAttachments_();
        }
      };
      reader.readAsDataURL(file);
      return;
    }
    if (this.tool_ !== 'addFiles') {
      this.enterTool_('addFiles');
    }
    this.file_ = {name: file.name, type: file.type, size: file.size};
    this.renderAttachments_();
  }

  private clearAttachments_() {
    this.image_ = '';
    this.file_ = null;
    this.renderAttachments_();
  }

  private renderAttachments_() {
    this.attachments_.replaceChildren();
    if (this.image_) {
      const thumb = document.createElement('div');
      thumb.className = 'prompt-thumb';
      const img = document.createElement('img');
      img.src = this.image_;
      img.alt = '';
      thumb.append(img, this.makeRemove_());
      this.attachments_.appendChild(thumb);
    } else if (this.file_) {
      const card = document.createElement('div');
      card.className = 'prompt-file';
      const words = document.createElement('span');
      words.className = 'words';
      const kind = fileKind(this.file_);
      const meta = kind ? `${kind} · ${fileSize(this.file_.size)}` :
                          fileSize(this.file_.size);
      words.append(
          makeText('name', this.file_.name), makeText('meta', meta));
      card.append(makeIcon('paperclip', 20), words, this.makeRemove_());
      this.attachments_.appendChild(card);
    }
    this.attachments_.hidden = !this.image_ && !this.file_;
    this.updateSend_();
  }

  private makeRemove_(): HTMLButtonElement {
    const remove = document.createElement('button');
    remove.className = 'prompt-remove';
    remove.setAttribute('aria-label', this.strings_.removeAttachment);
    remove.title = this.strings_.removeAttachment;
    remove.appendChild(makeIcon('x', 12));
    remove.addEventListener('mousedown', e => e.preventDefault());
    remove.addEventListener('click', () => {
      this.clearAttachments_();
      this.field_.focus();
    });
    return remove;
  }

  // Enter in a mode: the mode's Google page, with what is typed.
  private submitTool_(tool: SearchBoxTool) {
    const query = this.field_.value.trim();
    if (this.sending_) {
      return;
    }
    if (tool === 'addImages' && this.image_) {
      this.markSending_();
      this.delegate_.searchImage(this.image_, query).then(sent => {
        if (sent) {
          return;
        }
        // Lens refused the picture or it could not be prepared: say so,
        // then open Lens without it so it can be dropped there.
        this.hint_.textContent = this.strings_.lensFallback;
        setTimeout(() => {
          this.delegate_.openTool('addImages', query);
        }, LENS_FALLBACK_DELAY_MS);
      });
      return;
    }
    if ((tool === 'createImages' || tool === 'canvas') && !query) {
      return;
    }
    if (tool === 'addFiles' && !query && !this.file_) {
      return;
    }
    this.markSending_();
    this.delegate_.openTool(tool, query);
  }

  private markSending_() {
    this.sending_ = true;
    this.updateSend_();
    setTimeout(() => {
      this.sending_ = false;
      this.updateSend_();
    }, SENDING_RESET_MS);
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
    if (this.tool_) {
      // A mode hands off on Enter: no suggestions.
      return;
    }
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
    if (this.tool_) {
      this.onToolKeydown_(e, this.tool_);
      return;
    }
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

  // Keys while a mode is on: Enter sends, Shift+Enter is a new line, Esc
  // or Backspace in an empty field leave the mode.
  private onToolKeydown_(e: KeyboardEvent, tool: SearchBoxTool) {
    if (e.key === 'Enter' && !e.shiftKey && !e.isComposing) {
      e.preventDefault();
      this.submitTool_(tool);
    } else if (e.key === 'Escape') {
      e.preventDefault();
      this.leaveTool_();
    } else if (
        e.key === 'Backspace' && !this.field_.value &&
        !e.isComposing) {
      e.preventDefault();
      this.leaveTool_();
    }
  }

  private submitTyped_() {
    if (this.tool_) {
      this.submitTool_(this.tool_);
      return;
    }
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
    if (this.tool_) {
      this.close_();
      return;
    }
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
