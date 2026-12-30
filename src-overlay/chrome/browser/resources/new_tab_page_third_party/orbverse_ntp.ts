// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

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

import type {OrbverseClosedTab, OrbverseHandlerRemote, OrbversePageCallbackRouter, OrbversePageSettings, OrbverseSavedGroup, OrbverseSuggestion} from './new_tab_page_third_party.mojom-webui.js';
import {OrbverseTool} from './new_tab_page_third_party.mojom-webui.js';
import {OrbverseSearchBox} from './orbverse_search_box.js';
import type {SearchBoxMode, SearchBoxTool} from './orbverse_search_box.js';

// What the page shows is kept in profile prefs (Settings > Appearance > New
// tab page shows the same switches); the page's own storage only holds a
// picture of the person's own, which is too big for a pref. Versions before
// webui/0018 kept the switches in the page's storage under these names: they
// are moved to the prefs once (moveLocalSettings_()).
const STORAGE_PREFIX = 'orbverse.ntp.';
const OLD_SWITCHES = ['logo', 'search', 'closed', 'groups', 'background'];
const BACKGROUNDS = ['none', 'winter', 'dusk', 'pines', 'own'];
// A picture of the person's own is scaled to fit this many pixels wide
// before it is kept, so it fits in the page's storage.
const OWN_PICTURE_MAX_WIDTH = 2560;
// The prompt box's modes ("+" menu items), as the browser knows them (the
// browser builds the Google addresses; docs/NTP-PROMPT-BOX.md "Modes").
const TOOLS: Record<SearchBoxTool, OrbverseTool> = {
  addImages: OrbverseTool.kAddImages,
  addFiles: OrbverseTool.kAddFiles,
  createImages: OrbverseTool.kCreateImages,
  canvas: OrbverseTool.kCanvas,
};
// Image mode: the picture is drawn again at most this many pixels a side
// (Chromium's own Lens image search sends at most 1000) and sent as a JPEG,
// which keeps the upload small and drops the original's metadata (camera,
// place). Matches kLensMaxImageSide in orbverse_ntp_handler.cc.
const LENS_MAX_SIDE = 1000;
const LENS_JPEG_QUALITY = 0.9;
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

function readOldFlag(name: string, fallback: boolean): boolean {
  const value = window.localStorage.getItem(STORAGE_PREFIX + name);
  return value === null ? fallback : value === 'true';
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

interface LensImage {
  bytes: number[];
  width: number;
  height: number;
}

// The picture (a data: URL) drawn again for Google Lens, in this page's
// memory only; null when it cannot be decoded.
function encodeForLens(dataUrl: string): Promise<LensImage|null> {
  return new Promise(resolve => {
    const image = new Image();
    image.onerror = () => resolve(null);
    image.onload = () => {
      const scale = Math.min(
          1, LENS_MAX_SIDE / Math.max(image.naturalWidth, image.naturalHeight));
      const canvas = document.createElement('canvas');
      canvas.width = Math.max(1, Math.round(image.naturalWidth * scale));
      canvas.height = Math.max(1, Math.round(image.naturalHeight * scale));
      const context = canvas.getContext('2d');
      if (!context) {
        resolve(null);
        return;
      }
      // JPEG has no transparency: transparent parts become white.
      context.fillStyle = '#fff';
      context.fillRect(0, 0, canvas.width, canvas.height);
      context.drawImage(image, 0, 0, canvas.width, canvas.height);
      canvas.toBlob(blob => {
        if (!blob) {
          resolve(null);
          return;
        }
        blob.arrayBuffer().then(
            buffer => resolve({
              bytes: Array.from(new Uint8Array(buffer)),
              width: canvas.width,
              height: canvas.height,
            }),
            () => resolve(null));
      }, 'image/jpeg', LENS_JPEG_QUALITY);
    };
    image.src = dataUrl;
  });
}

function makeText(className: string, text: string): HTMLSpanElement {
  const span = document.createElement('span');
  span.className = className;
  span.textContent = text;
  return span;
}

export class OrbverseNtp {
  private handler_: OrbverseHandlerRemote;
  private searchBox_: OrbverseSearchBox;
  private customLinks_: boolean = true;
  private shortcutsVisible_: boolean = true;
  // The first values come with the page; changes from Settings or another
  // tab arrive through OrbversePage.pageSettingsChanged.
  private settings_: OrbversePageSettings = {
    logo: loadTimeData.getBoolean('orbverseLogoVisible'),
    searchBox: loadTimeData.getBoolean('orbverseSearchBoxVisible'),
    recentlyClosed: loadTimeData.getBoolean('orbverseClosedVisible'),
    tabGroups: loadTimeData.getBoolean('orbverseGroupsVisible'),
    background: loadTimeData.getString('orbverseBackgroundName'),
  };

  constructor(
      handler: OrbverseHandlerRemote, router: OrbversePageCallbackRouter) {
    this.handler_ = handler;
    // The prompt box is its own component (orbverse_search_box.ts/.css,
    // docs/NTP-PROMPT-BOX.md); this is its whole contract with the browser.
    this.searchBox_ = new OrbverseSearchBox(
        getElement('searchBox'), {
          submit: (query: string, mode: SearchBoxMode) => {
            this.handler_.search(query, mode === 'ai');
          },
          openTool: (tool: SearchBoxTool, query: string) => {
            this.handler_.openTool(TOOLS[tool], query);
          },
          searchImage: async (image: string, query: string):
              Promise<boolean> => {
                const encoded = await encodeForLens(image);
                if (!encoded) {
                  return false;
                }
                const {sent} = await this.handler_.searchImageWithLens(
                    encoded.bytes, encoded.width, encoded.height, query);
                return sent;
              },
          openUrl: (url: string) => this.handler_.openUrl(url),
          queryAutocomplete: (query: string) => {
            this.handler_.queryAutocomplete(query);
          },
          stopAutocomplete: () => this.handler_.stopAutocomplete(),
        },
        {
          placeholder: loadTimeData.getString('orbversePromptHint'),
          modes: loadTimeData.getString('orbversePromptModes'),
          modeAi: loadTimeData.getString('orbverseModeAi'),
          modeSearch: loadTimeData.getString('orbverseModeSearch'),
          askAi: loadTimeData.getString('orbverseAskAi'),
          searchWith: loadTimeData.getStringF('orbverseSearchWith', 'Google'),
          enter: loadTimeData.getString('orbverseEnterHint'),
          history: loadTimeData.getString('orbverseHistoryHint'),
          send: loadTimeData.getString('orbverseSend'),
          plus: loadTimeData.getString('orbversePlus'),
          addImages: loadTimeData.getString('orbverseAddImages'),
          addFiles: loadTimeData.getString('orbverseAddFiles'),
          createImages: loadTimeData.getString('orbverseCreateImages'),
          canvas: loadTimeData.getString('orbverseCanvas'),
          modeImage: loadTimeData.getString('orbverseModeImage'),
          modeFile: loadTimeData.getString('orbverseModeFile'),
          modeCreate: loadTimeData.getString('orbverseModeCreate'),
          modeCanvas: loadTimeData.getString('orbverseModeCanvas'),
          modeClose: loadTimeData.getString('orbverseModeClose'),
          hintImage: loadTimeData.getString('orbverseHintImage'),
          hintFile: loadTimeData.getString('orbverseHintFile'),
          hintCreate: loadTimeData.getString('orbverseHintCreate'),
          hintCanvas: loadTimeData.getString('orbverseHintCanvas'),
          placeholderImage: loadTimeData.getString('orbversePlaceholderImage'),
          placeholderFile: loadTimeData.getString('orbversePlaceholderFile'),
          placeholderCreate:
              loadTimeData.getString('orbversePlaceholderCreate'),
          placeholderCanvas:
              loadTimeData.getString('orbversePlaceholderCanvas'),
          removeAttachment: loadTimeData.getString('orbverseRemoveAttachment'),
          lensFallback: loadTimeData.getString('orbverseLensFallback'),
        });
    router.suggestionsChanged.addListener(
        (query: string, suggestions: OrbverseSuggestion[]) => {
          this.searchBox_.setSuggestions(query, suggestions);
        });
    this.handler_.getSearchEngineName().then(({name}) => {
      if (name) {
        this.searchBox_.setSearchWith(
            loadTimeData.getStringF('orbverseSearchWith', name));
      }
    });

    router.listsChanged.addListener(() => this.refreshLists_());
    router.pageSettingsChanged.addListener(
        (settings: OrbversePageSettings) => {
          const listsChanged =
              settings.recentlyClosed !== this.settings_.recentlyClosed ||
              settings.tabGroups !== this.settings_.tabGroups;
          this.settings_ = settings;
          this.applySwitches_();
          this.applyBackground_();
          if (listsChanged) {
            this.refreshLists_();
          }
        });
    router.shortcutSettingsChanged.addListener(
        (visible: boolean, customLinks: boolean) => {
          this.shortcutsVisible_ = visible;
          this.customLinks_ = customLinks;
          this.applySwitches_();
        });
    if (loadTimeData.getBoolean('orbverseMoveLocalSettings')) {
      this.moveLocalSettings_();
    }
    document.addEventListener('visibilitychange', () => {
      if (document.visibilityState === 'visible') {
        this.refreshLists_();
      }
    });

    this.setUpCustomise_();
    this.setUpShortcuts_();
    this.applySwitches_();
    this.applyBackground_();
    this.refreshLists_();
    // A new tab starts with the cursor in the address bar (Chromium's
    // default; owner decision 2026-12-31, docs/NTP-PROMPT-BOX.md). The box
    // takes it when clicked, or with "/" while the page has focus.
    document.addEventListener('keydown', (event: KeyboardEvent) => {
      if (event.key !== '/' || event.ctrlKey || event.metaKey ||
          event.altKey || !this.settings_.searchBox) {
        return;
      }
      const target = event.composedPath()[0];
      if (target instanceof HTMLElement &&
          (target.isContentEditable || target.tagName === 'INPUT' ||
           target.tagName === 'TEXTAREA')) {
        return;
      }
      event.preventDefault();
      this.searchBox_.focus();
    });
  }

  // Switches an older version kept in the page's storage become the prefs,
  // once; the picture of the person's own stays in the page's storage.
  private moveLocalSettings_() {
    const storage = window.localStorage;
    const old = storage.getItem(STORAGE_PREFIX + 'background');
    this.settings_ = {
      logo: readOldFlag('logo', this.settings_.logo),
      searchBox: readOldFlag('search', this.settings_.searchBox),
      recentlyClosed: readOldFlag('closed', this.settings_.recentlyClosed),
      tabGroups: readOldFlag('groups', this.settings_.tabGroups),
      background: old !== null && BACKGROUNDS.includes(old) ?
          old :
          this.settings_.background,
    };
    this.handler_.setPageSettings(this.settings_);
    for (const name of OLD_SWITCHES) {
      storage.removeItem(STORAGE_PREFIX + name);
    }
  }

  private savePageSettings_() {
    this.handler_.setPageSettings(this.settings_);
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
    const showClosed = this.settings_.recentlyClosed;
    const showGroups = this.settings_.tabGroups;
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
    this.bindToggle_('searchToggle', 'searchBox');
    this.bindToggle_('closedToggle', 'recentlyClosed');
    this.bindToggle_('groupsToggle', 'tabGroups');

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

  private bindToggle_(
      id: string,
      name: 'logo'|'searchBox'|'recentlyClosed'|'tabGroups') {
    const toggle = getElement<CrToggleElement>(id);
    toggle.addEventListener('change', () => {
      const settings = {...this.settings_};
      settings[name] = toggle.checked;
      this.settings_ = settings;
      this.savePageSettings_();
      this.applySwitches_();
      if (name === 'recentlyClosed' || name === 'tabGroups') {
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
    const logo = this.settings_.logo;
    const search = this.settings_.searchBox;
    getElement('logo').hidden = !logo;
    getElement('searchBox').hidden = !search;
    getElement('shortcuts').hidden = !this.shortcutsVisible_;
    getElement<CrToggleElement>('logoToggle').checked = logo;
    getElement<CrToggleElement>('searchToggle').checked = search;
    getElement<CrToggleElement>('closedToggle').checked =
        this.settings_.recentlyClosed;
    getElement<CrToggleElement>('groupsToggle').checked =
        this.settings_.tabGroups;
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
    this.settings_ = {
      ...this.settings_,
      background: BACKGROUNDS.includes(name) ? name : 'none',
    };
    this.savePageSettings_();
    this.applyBackground_();
  }

  private applyBackground_() {
    let name = this.settings_.background || 'none';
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
