// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// chrome://welcome: the first-run onboarding (docs/ONBOARDING-PLAN.md,
// design/pictures-new/Onboard_*.png). Six short steps, each its own URL so
// Back, Forward, Alt+Left and reload work: / Hello, /import Bring your stuff,
// /look Make it yours, /privacy Private by default, /default Open links in
// Orbverse, /done You're set. Every step can be skipped; every setting is the
// same one Settings shows. "Make default" and "Pin" only ask Windows; Orbverse
// can never change those on its own. Nothing here needs an account, and only
// the import step reads anything (the other browsers' files, on this PC).

import '/strings.m.js';

import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import {CrLitElement} from 'chrome://resources/lit/v3_0/lit.rollup.js';
import type {PropertyValues} from 'chrome://resources/lit/v3_0/lit.rollup.js';

import type {WelcomeBrowserProxy} from './browser_proxy.js';
import {WelcomeBrowserProxyImpl} from './browser_proxy.js';
import {ColorScheme, ImportItem, ImportItemState, PrivacySetting, Shortcut} from './welcome.mojom-webui.js';
import type {DefaultBrowserState, ImportItemProgress, ImportProgress, ImportSource, PrivacyRow} from './welcome.mojom-webui.js';
import {getCss} from './welcome_app.css.js';
import {getHtml} from './welcome_app.html.js';
import type {IconName} from './welcome_icons.js';

export enum Step {
  HELLO = 0,
  IMPORT = 1,
  LOOK = 2,
  PRIVACY = 3,
  DEFAULT = 4,
  DONE = 5,
}

const STEP_COUNT = 6;
const STEP_PATHS: readonly string[] =
    ['/', '/import', '/look', '/privacy', '/default', '/done'];

type ImportPhase = 'pick'|'run'|'done';

// What each history entry of this page carries.
interface StepHistoryState {
  orbverseStep: number;
  // How many entries of this page lie before this one; 0 means Back would
  // leave the page, so Back replaces the entry instead.
  depth: number;
}

const ITEM_ORDER: readonly ImportItem[] = [
  ImportItem.kBookmarks,
  ImportItem.kPasswords,
  ImportItem.kHistory,
  ImportItem.kAutofill,
];

const ITEM_STRINGS = new Map<ImportItem, string>([
  [ImportItem.kBookmarks, 'importBookmarks'],
  [ImportItem.kPasswords, 'importPasswords'],
  [ImportItem.kHistory, 'importHistory'],
  [ImportItem.kAutofill, 'importAutofill'],
]);

// The window colours, in the order of Settings, Appearance, Colour.
const HUES: readonly string[] = [
  'grey',
  'blue',
  'red',
  'yellow',
  'green',
  'pink',
  'purple',
  'cyan',
  'orange',
];

interface PrivacyRowInfo {
  icon: IconName;
  label: string;
  sublabel: string;
}

const PRIVACY_ROWS = new Map<PrivacySetting, PrivacyRowInfo>([
  [
    PrivacySetting.kAdblock,
    {icon: 'shield', label: 'adblock', sublabel: 'adblockSublabel'},
  ],
  [
    PrivacySetting.kSecureDns,
    {icon: 'lock', label: 'secureDns', sublabel: 'secureDnsSublabel'},
  ],
  [
    PrivacySetting.kFingerprinting,
    {
      icon: 'fingerprint',
      label: 'fingerprinting',
      sublabel: 'fingerprintingSublabel',
    },
  ],
  [
    PrivacySetting.kStripTracking,
    {
      icon: 'link-2-off',
      label: 'stripTracking',
      sublabel: 'stripTrackingSublabel',
    },
  ],
  [
    PrivacySetting.kGlobalPrivacyControl,
    {icon: 'hand', label: 'gpc', sublabel: 'gpcSublabel'},
  ],
]);

interface ShortcutInfo {
  label: string;
  keys: string[];
}

const SHORTCUTS = new Map<Shortcut, ShortcutInfo>([
  [
    Shortcut.kCommandBar,
    {label: 'shortcutCommandBar', keys: ['keyCtrl', 'K']},
  ],
  [
    Shortcut.kAddressBar,
    {label: 'shortcutAddressBar', keys: ['keyCtrl', 'L']},
  ],
  [
    Shortcut.kSplitView,
    {label: 'shortcutSplitView', keys: ['keyAlt', 'keyShift', 'N']},
  ],
  [
    Shortcut.kScreenshot,
    {label: 'shortcutScreenshot', keys: ['keyCtrl', 'keyShift', 'S']},
  ],
]);

// How long the "Imported from Chrome" notice stays on a later step.
const TOAST_MS = 4000;

function stepFromPath(path: string): Step {
  const index = STEP_PATHS.indexOf(path.replace(/\/+$/, '') || '/');
  return index < 0 ? Step.HELLO : index as Step;
}

function isStepHistoryState(state: unknown): state is StepHistoryState {
  return typeof state === 'object' && state !== null &&
      'orbverseStep' in state && 'depth' in state;
}

export class WelcomeAppElement extends CrLitElement {
  static get is() {
    return 'welcome-app';
  }

  static override get styles() {
    return getCss();
  }

  override render() {
    return getHtml.bind(this)();
  }

  static override get properties() {
    return {
      step_: {type: Number},
      goingBack_: {type: Boolean},

      canBeDefault_: {type: Boolean},
      isDefault_: {type: Boolean},
      settingsOpened_: {type: Boolean},
      makeDefaultPending_: {type: Boolean},
      canOfferPin_: {type: Boolean},
      pinned_: {type: Boolean},
      pinPending_: {type: Boolean},

      sources_: {type: Array},
      selectedSourceId_: {type: Number},
      checkedItems_: {type: Array},
      importPhase_: {type: String},
      importSourceId_: {type: Number},
      importItems_: {type: Array},
      toast_: {type: String},

      colorScheme_: {type: Number},
      windowTint_: {type: Number},

      privacyRows_: {type: Array},
      shortcuts_: {type: Array},
    };
  }

  protected accessor step_: Step = Step.HELLO;
  protected accessor goingBack_: boolean = false;

  protected accessor canBeDefault_: boolean = false;
  protected accessor isDefault_: boolean = false;
  protected accessor settingsOpened_: boolean = false;
  protected accessor makeDefaultPending_: boolean = false;
  protected accessor canOfferPin_: boolean = false;
  protected accessor pinned_: boolean = false;
  protected accessor pinPending_: boolean = false;

  // Null while detection runs.
  protected accessor sources_: ImportSource[]|null = null;
  protected accessor selectedSourceId_: number = -1;
  protected accessor checkedItems_: ImportItem[] =
      [ImportItem.kBookmarks, ImportItem.kPasswords, ImportItem.kHistory];
  protected accessor importPhase_: ImportPhase = 'pick';
  protected accessor importSourceId_: number = -1;
  protected accessor importItems_: ImportItemProgress[] = [];
  protected accessor toast_: string = '';

  protected accessor colorScheme_: ColorScheme = ColorScheme.kSystem;
  protected accessor windowTint_: number = 0;

  protected accessor privacyRows_: PrivacyRow[] = [];
  protected accessor shortcuts_: Shortcut[] =
      [Shortcut.kAddressBar, Shortcut.kSplitView];

  private proxy_: WelcomeBrowserProxy = WelcomeBrowserProxyImpl.getInstance();
  private listenerIds_: number[] = [];
  private toastTimer_: number = 0;
  // Step 5 is never skipped until its state is known, and no longer once it
  // has been shown (Back from step 6 after "Make default" returns to it).
  private defaultStateLoaded_: boolean = false;
  private defaultStepShown_: boolean = false;
  private darkQuery_: MediaQueryList = window.matchMedia('(prefers-color-scheme: dark)');

  // Coming back from Windows Settings focuses the window again.
  private onWindowFocus_ = () => this.refreshDefaultState_();
  private onPopState_ = (e: PopStateEvent) => this.handlePopState_(e);
  private onKeyDown_ = (e: KeyboardEvent) => this.handleKeyDown_(e);
  private onColorSchemeChange_ = () => this.reloadColors_();

  override connectedCallback() {
    super.connectedCallback();
    window.addEventListener('focus', this.onWindowFocus_);
    window.addEventListener('popstate', this.onPopState_);
    document.addEventListener('keydown', this.onKeyDown_);
    this.darkQuery_.addEventListener('change', this.onColorSchemeChange_);

    const router = this.proxy_.callbackRouter;
    this.listenerIds_ = [
      router.onThemeChanged.addListener(() => this.reloadColors_()),
      router.onImportProgress.addListener(
          (progress: ImportProgress) => this.applyImportProgress_(progress)),
    ];

    // A reload, or a link to one step, stays on that step.
    const state: unknown = history.state;
    if (isStepHistoryState(state)) {
      this.step_ = state.orbverseStep as Step;
    } else {
      this.step_ = stepFromPath(location.pathname);
      history.replaceState(
          {orbverseStep: this.step_, depth: 0} satisfies StepHistoryState, '',
          STEP_PATHS[this.step_]);
    }

    this.loadState_();
  }

  override disconnectedCallback() {
    super.disconnectedCallback();
    window.removeEventListener('focus', this.onWindowFocus_);
    window.removeEventListener('popstate', this.onPopState_);
    document.removeEventListener('keydown', this.onKeyDown_);
    this.darkQuery_.removeEventListener('change', this.onColorSchemeChange_);
    for (const id of this.listenerIds_) {
      this.proxy_.callbackRouter.removeListener(id);
    }
    this.listenerIds_ = [];
    clearTimeout(this.toastTimer_);
  }

  override updated(changedProperties: PropertyValues<this>) {
    super.updated(changedProperties);
    const changed = changedProperties as Map<PropertyKey, unknown>;
    if (this.step_ === Step.DEFAULT && this.defaultStateLoaded_) {
      this.defaultStepShown_ = true;
    }
    if (changed.has('step_') && changed.get('step_') !== undefined) {
      // The new step's heading takes focus so screen readers announce it.
      this.shadowRoot.querySelector<HTMLElement>('h1')?.focus(
          {preventScroll: true});
    }
  }

  private async loadState_() {
    const [defaultState, pinState, appearance, privacyRows, shortcuts] =
        await Promise.all([
          this.proxy_.getDefaultBrowserState(),
          this.proxy_.getPinState(),
          this.proxy_.getAppearance(),
          this.proxy_.getPrivacyState(),
          this.proxy_.getShortcuts(),
        ]);
    this.applyDefaultState_(defaultState);
    this.canOfferPin_ = pinState.canOffer;
    this.pinned_ = pinState.pinned;
    this.colorScheme_ = appearance.colorScheme;
    this.windowTint_ = appearance.windowTint;
    this.privacyRows_ = privacyRows;
    this.shortcuts_ = shortcuts;
    this.defaultStateLoaded_ = true;
    if (this.step_ === Step.DEFAULT && this.shouldSkipDefaultStep_()) {
      this.showStep_(Step.DONE, /*goingBack=*/ false, /*replace=*/ true);
    }

    const sources = await this.proxy_.getImportSources();
    this.sources_ = sources;
    this.selectedSourceId_ = sources[0]?.id ?? -1;
  }

  // Navigation ---------------------------------------------------------------

  private currentDepth_(): number {
    const state: unknown = history.state;
    return isStepHistoryState(state) ? state.depth : 0;
  }

  // Step 5 is left out when Orbverse already is the default (and pinned, if
  // pinning can be offered), or when neither can be offered.
  private shouldSkipDefaultStep_(): boolean {
    if (!this.defaultStateLoaded_ || this.defaultStepShown_) {
      return false;
    }
    const defaultSettled = !this.canBeDefault_ || this.isDefault_;
    const pinSettled = !this.canOfferPin_ || this.pinned_;
    return defaultSettled && pinSettled;
  }

  private showStep_(step: Step, goingBack: boolean, replace: boolean) {
    const state: StepHistoryState = {
      orbverseStep: step,
      depth: replace ? this.currentDepth_() : this.currentDepth_() + 1,
    };
    if (replace) {
      history.replaceState(state, '', STEP_PATHS[step]);
    } else {
      history.pushState(state, '', STEP_PATHS[step]);
    }
    this.goingBack_ = goingBack;
    this.step_ = step;
  }

  private goForward_(from: Step = this.step_) {
    let next = from + 1;
    if (next === Step.DEFAULT && this.shouldSkipDefaultStep_()) {
      next = Step.DONE;
    }
    if (next >= STEP_COUNT) {
      this.proxy_.startBrowsing();
      return;
    }
    this.showStep_(next, /*goingBack=*/ false, /*replace=*/ false);
  }

  private goBack_() {
    if (this.step_ === Step.HELLO) {
      return;
    }
    if (this.currentDepth_() > 0) {
      history.back();  // handlePopState_() shows the step.
      return;
    }
    let previous = this.step_ - 1;
    if (previous === Step.DEFAULT && this.shouldSkipDefaultStep_()) {
      previous = Step.PRIVACY;
    }
    this.showStep_(previous, /*goingBack=*/ true, /*replace=*/ true);
  }

  private handlePopState_(e: PopStateEvent) {
    const state: unknown = e.state;
    const step = isStepHistoryState(state) ? state.orbverseStep as Step :
                                             stepFromPath(location.pathname);
    const goingBack = step < this.step_;
    if (step === Step.DEFAULT && this.shouldSkipDefaultStep_()) {
      if (goingBack && this.currentDepth_() > 0) {
        history.back();
        return;
      }
      this.showStep_(
          goingBack ? Step.PRIVACY : Step.DONE, goingBack, /*replace=*/ true);
      return;
    }
    this.goingBack_ = goingBack;
    this.step_ = step;
  }

  private handleKeyDown_(e: KeyboardEvent) {
    if (e.defaultPrevented) {
      return;
    }
    if (e.key === 'Escape' && !e.altKey && !e.ctrlKey && !e.metaKey) {
      // Nothing while a Windows dialog is up.
      if (this.makeDefaultPending_ || this.pinPending_) {
        return;
      }
      e.preventDefault();
      // Skips the step: Get started on Hello, Start browsing on You're set.
      this.goForward_();
      return;
    }
    if (e.key === 'ArrowLeft' && e.altKey && !e.ctrlKey && !e.metaKey &&
        !e.shiftKey && this.step_ !== Step.HELLO) {
      e.preventDefault();
      this.goBack_();
    }
  }

  // Template helpers ---------------------------------------------------------

  protected i18n_(id: string, ...args: string[]): string {
    return args.length ? loadTimeData.getStringF(id, ...args) :
                         loadTimeData.getString(id);
  }

  protected isStep_(step: Step): boolean {
    return this.step_ === step;
  }

  protected stepClass_(): string {
    return this.goingBack_ ? 'step back' : 'step forward';
  }

  protected stepLabel_(): string {
    return this.i18n_(
        'stepLabel', String(this.step_ + 1), String(STEP_COUNT));
  }

  protected dots_(): number[] {
    return [0, 1, 2, 3, 4, 5];
  }

  protected dotClass_(index: number): string {
    if (index === this.step_) {
      return 'dot current';
    }
    return index < this.step_ ? 'dot past' : 'dot';
  }

  protected showFooter_(): boolean {
    return this.step_ !== Step.HELLO && this.step_ !== Step.DONE;
  }

  protected showSkip_(): boolean {
    return !(this.step_ === Step.IMPORT && this.importPhase_ === 'done');
  }

  protected primaryLabel_(): string {
    if (this.step_ === Step.IMPORT && this.importPhase_ === 'pick' &&
        this.hasSources_()) {
      return this.i18n_('importButton');
    }
    return this.i18n_('continueLabel');
  }

  protected primaryDisabled_(): boolean {
    return this.step_ === Step.IMPORT && this.importPhase_ === 'pick' &&
        this.hasSources_() && this.itemsToImport_().length === 0;
  }

  // Event handlers: navigation -----------------------------------------------

  protected onGetStartedClick_() {
    this.goForward_();
  }

  protected onSkipSetupClick_() {
    // Defaults kept, nothing imported, nothing asked of Windows; the
    // shortcuts are still worth a look.
    this.showStep_(Step.DONE, /*goingBack=*/ false, /*replace=*/ false);
  }

  protected onBackClick_() {
    this.goBack_();
  }

  protected onSkipClick_() {
    this.goForward_();
  }

  protected onPrimaryClick_() {
    if (this.step_ === Step.IMPORT && this.importPhase_ === 'pick' &&
        this.hasSources_()) {
      this.startImport_();
      return;
    }
    this.goForward_();
  }

  protected onStartBrowsingClick_() {
    this.proxy_.startBrowsing();
  }

  // Step 2: Bring your stuff -------------------------------------------------

  protected sourcesLoading_(): boolean {
    return this.sources_ === null;
  }

  protected hasSources_(): boolean {
    return !!this.sources_ && this.sources_.length > 0;
  }

  protected noSources_(): boolean {
    return !!this.sources_ && this.sources_.length === 0;
  }

  protected sourceList_(): ImportSource[] {
    return this.sources_ || [];
  }

  private selectedSource_(): ImportSource|null {
    return this.sourceList_().find(s => s.id === this.selectedSourceId_) ||
        null;
  }

  private importSource_(): ImportSource|null {
    return this.sourceList_().find(s => s.id === this.importSourceId_) ||
        null;
  }

  protected initial_(source: ImportSource|null): string {
    return source ? source.browserName.charAt(0) : '';
  }

  protected importInitial_(): string {
    return this.initial_(this.importSource_());
  }

  protected profileLine_(source: ImportSource): string {
    return this.i18n_('importProfile', source.profileName);
  }

  protected isSelected_(source: ImportSource): boolean {
    return source.id === this.selectedSourceId_;
  }

  protected sourceTabIndex_(source: ImportSource): number {
    return this.isSelected_(source) ? 0 : -1;
  }

  protected onSourceClick_(e: Event) {
    const id = Number((e.currentTarget as HTMLElement).dataset['id']);
    this.selectedSourceId_ = id;
  }

  // Arrow keys move between the radio rows (and pick), as in a radiogroup.
  protected onSourceKeydown_(e: KeyboardEvent) {
    const delta = e.key === 'ArrowDown' || e.key === 'ArrowRight' ? 1 :
        e.key === 'ArrowUp' || e.key === 'ArrowLeft'               ? -1 :
                                                                     0;
    if (!delta || e.altKey) {
      return;
    }
    e.preventDefault();
    const list = this.sourceList_();
    const index = list.findIndex(s => s.id === this.selectedSourceId_);
    const next = list[(index + delta + list.length) % list.length];
    if (!next) {
      return;
    }
    this.selectedSourceId_ = next.id;
    this.updateComplete.then(() => {
      this.shadowRoot.querySelector<HTMLElement>(`[data-id="${next.id}"]`)
          ?.focus();
    });
  }

  // The items the picked source can give; the others are hidden.
  protected offeredItems_(): ImportItem[] {
    const source = this.selectedSource_();
    return source ? ITEM_ORDER.filter(item => source.items.includes(item)) :
                    [];
  }

  private itemsToImport_(): ImportItem[] {
    return this.offeredItems_().filter(
        item => this.checkedItems_.includes(item));
  }

  protected itemLabel_(item: ImportItem): string {
    return this.i18n_(ITEM_STRINGS.get(item) || 'importBookmarks');
  }

  protected isChecked_(item: ImportItem): boolean {
    return this.checkedItems_.includes(item);
  }

  protected onItemClick_(e: Event) {
    const item = Number((e.currentTarget as HTMLElement).dataset['item']) as
        ImportItem;
    this.checkedItems_ = this.isChecked_(item) ?
        this.checkedItems_.filter(i => i !== item) :
        [...this.checkedItems_, item];
  }

  protected isPicking_(): boolean {
    return this.importPhase_ === 'pick';
  }

  protected importHeading_(): string {
    const name = this.importSource_()?.browserName || '';
    return this.importPhase_ === 'done' ? this.i18n_('importDone', name) :
                                          this.i18n_('importRunning', name);
  }

  protected importSubheading_(): string {
    return this.i18n_(
        this.importPhase_ === 'done' ? 'importDoneSub' : 'importRunningSub');
  }

  protected progressWidth_(): string {
    const total = this.importItems_.length;
    if (!total) {
      return '0%';
    }
    const ended = this.importItems_.filter(i => this.hasEnded_(i)).length;
    const running =
        this.importItems_.some(i => i.state === ImportItemState.kRunning) ?
        0.5 :
        0;
    return `${Math.round(100 * Math.min(1, (ended + running) / total))}%`;
  }

  private hasEnded_(item: ImportItemProgress): boolean {
    return item.state !== ImportItemState.kWaiting &&
        item.state !== ImportItemState.kRunning;
  }

  protected isItemState_(item: ImportItemProgress, state: ImportItemState):
      boolean {
    return item.state === state;
  }

  protected itemStatus_(item: ImportItemProgress): string {
    const name = this.importSource_()?.browserName || '';
    switch (item.state) {
      case ImportItemState.kWaiting:
        return this.i18n_('importItemWaiting');
      case ImportItemState.kRunning:
        return this.i18n_('importItemRunning');
      case ImportItemState.kDone:
        return item.countLabel;
      case ImportItemState.kFailed:
        return this.i18n_('importItemFailed');
      case ImportItemState.kSourceLocked:
        return this.i18n_('importLocked', name);
      case ImportItemState.kPasswordsLocked:
        return item.countLabel ?
            `${item.countLabel} · ${this.i18n_('importPasswordsLocked', name)}` :
            this.i18n_('importPasswordsLocked', name);
      default:
        return '';
    }
  }

  protected showPasswordsHelp_(): boolean {
    return this.importItems_.some(
        i => i.state === ImportItemState.kPasswordsLocked);
  }

  protected passwordsHelp_(): string {
    return this.i18n_(
        'importPasswordsHelp', this.importSource_()?.browserName || '');
  }

  private startImport_() {
    const source = this.selectedSource_();
    const items = this.itemsToImport_();
    if (!source || !items.length) {
      return;
    }
    this.importSourceId_ = source.id;
    this.importItems_ = items.map(
        item => ({item, state: ImportItemState.kWaiting, countLabel: ''}));
    this.importPhase_ = 'run';
    this.proxy_.startImport(source.id, items);
  }

  protected onRetryClick_() {
    const locked = this.importItems_.filter(
        i => i.state === ImportItemState.kSourceLocked);
    if (!locked.length) {
      return;
    }
    this.importItems_ = this.importItems_.map(
        i => i.state === ImportItemState.kSourceLocked ?
            {...i, state: ImportItemState.kWaiting} :
            i);
    this.importPhase_ = 'run';
    this.proxy_.startImport(this.importSourceId_, locked.map(i => i.item));
  }

  protected onPasswordFileClick_() {
    this.proxy_.openPasswordFileImport();
  }

  private applyImportProgress_(progress: ImportProgress) {
    if (progress.sourceId !== this.importSourceId_) {
      return;
    }
    const updates = new Map(progress.items.map(i => [i.item, i]));
    this.importItems_ = this.importItems_.map(i => updates.get(i.item) || i);
    if (!progress.finished) {
      return;
    }
    this.importPhase_ = 'done';
    if (this.step_ !== Step.IMPORT) {
      // The user carried on: a short notice wherever they are now.
      this.toast_ =
          this.i18n_('importDone', this.importSource_()?.browserName || '');
      clearTimeout(this.toastTimer_);
      this.toastTimer_ = setTimeout(() => {
        this.toast_ = '';
      }, TOAST_MS);
    }
  }

  // Step 3: Make it yours ----------------------------------------------------

  protected modes_(): ColorScheme[] {
    return [ColorScheme.kSystem, ColorScheme.kLight, ColorScheme.kDark];
  }

  protected modeLabel_(mode: ColorScheme): string {
    return this.i18n_(
        mode === ColorScheme.kLight      ? 'modeLight' :
            mode === ColorScheme.kDark ? 'modeDark' :
                                         'modeSystem');
  }

  protected isMode_(mode: ColorScheme): boolean {
    return this.colorScheme_ === mode;
  }

  protected onModeClick_(e: Event) {
    const mode = Number((e.currentTarget as HTMLElement).dataset['mode']) as
        ColorScheme;
    this.colorScheme_ = mode;
    this.proxy_.setColorScheme(mode);
  }

  protected hues_(): number[] {
    return HUES.map((_, index) => index);
  }

  protected hueClass_(index: number): string {
    return `hue-dot hue-${HUES[index]}`;
  }

  protected hueName_(index: number): string {
    const hue = HUES[index] || 'grey';
    return this.i18n_(`hue${hue.charAt(0).toUpperCase()}${hue.slice(1)}`);
  }

  protected currentHueName_(): string {
    return this.hueName_(this.windowTint_);
  }

  protected isHue_(index: number): boolean {
    return this.windowTint_ === index;
  }

  protected onHueClick_(e: Event) {
    const index = Number((e.currentTarget as HTMLElement).dataset['hue']);
    this.windowTint_ = index;
    this.proxy_.setWindowTint(index);
  }

  // Reloads chrome://theme/colors.css so the page, and the mini window in the
  // preview, show the new mode and colour.
  private reloadColors_() {
    const link = document.querySelector<HTMLLinkElement>('#colorsCss');
    if (link) {
      link.href = `chrome://theme/colors.css?sets=ui,chrome&t=${Date.now()}`;
    }
  }

  // Step 4: Private by default -----------------------------------------------

  protected rowIcon_(row: PrivacyRow): IconName {
    return PRIVACY_ROWS.get(row.setting)?.icon || 'shield';
  }

  protected rowLabel_(row: PrivacyRow): string {
    return this.i18n_(PRIVACY_ROWS.get(row.setting)?.label || 'adblock');
  }

  protected rowSublabel_(row: PrivacyRow): string {
    return row.managed ?
        this.i18n_('managed') :
        this.i18n_(PRIVACY_ROWS.get(row.setting)?.sublabel || 'adblockSublabel');
  }

  protected rowLabelId_(row: PrivacyRow): string {
    return `privacy${row.setting}`;
  }

  protected onPrivacyClick_(e: Event) {
    const setting = Number((e.currentTarget as HTMLElement).dataset['setting']) as
        PrivacySetting;
    const row = this.privacyRows_.find(r => r.setting === setting);
    if (!row || row.managed) {
      return;
    }
    const enabled = !row.enabled;
    this.privacyRows_ = this.privacyRows_.map(
        r => r.setting === setting ? {...r, enabled} : r);
    this.proxy_.setPrivacySetting(setting, enabled);
  }

  // Step 5: Open links in Orbverse -------------------------------------------

  private async refreshDefaultState_() {
    this.applyDefaultState_(await this.proxy_.getDefaultBrowserState());
  }

  private applyDefaultState_(state: DefaultBrowserState|null) {
    if (!state) {
      return;
    }
    this.canBeDefault_ = state.canBeDefault;
    this.isDefault_ = state.isDefault;
  }

  protected defaultSublabel_(): string {
    return this.settingsOpened_ && !this.isDefault_ ?
        this.i18n_('settingsOpened') :
        this.i18n_('defaultBrowserSublabel');
  }

  protected async onMakeDefaultClick_() {
    if (this.makeDefaultPending_) {
      return;
    }
    this.settingsOpened_ = true;
    this.makeDefaultPending_ = true;
    this.applyDefaultState_(await this.proxy_.makeDefault());
    this.makeDefaultPending_ = false;
  }

  protected showPinRow_(): boolean {
    return this.canOfferPin_ || this.pinned_;
  }

  protected pinSublabel_(): string {
    return this.pinPending_ ? this.i18n_('pinAsking') :
                              this.i18n_('pinSublabel');
  }

  protected async onPinClick_() {
    if (this.pinPending_) {
      return;
    }
    this.pinPending_ = true;
    const pinned = await this.proxy_.pinToTaskbar();
    this.pinPending_ = false;
    this.pinned_ = pinned;
    if (!pinned) {
      // Windows said no: the row goes away; there is never an error here.
      this.canOfferPin_ = false;
    }
  }

  protected defaultNote_(): string {
    return this.i18n_(
        this.showPinRow_() && this.canBeDefault_ ? 'defaultNoteBoth' :
                                                   'defaultNote');
  }

  // Step 6: You're set -------------------------------------------------------

  protected shortcutLabel_(shortcut: Shortcut): string {
    return this.i18n_(SHORTCUTS.get(shortcut)?.label || 'shortcutAddressBar');
  }

  protected shortcutKeys_(shortcut: Shortcut): string[] {
    return (SHORTCUTS.get(shortcut)?.keys || [])
        .map(key => key.length > 1 ? this.i18n_(key) : key);
  }

  protected shortcutClass_(index: number): string {
    return `chip rise rise-${index}`;
  }
}

declare global {
  interface HTMLElementTagNameMap {
    'welcome-app': WelcomeAppElement;
  }
}

customElements.define(WelcomeAppElement.is, WelcomeAppElement);
