// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Mojo bridge to WelcomePageHandler (welcome.mojom,
// chrome/browser/ui/webui/orbverse/welcome).

import {PageCallbackRouter, PageHandlerFactory, PageHandlerRemote} from './welcome.mojom-webui.js';
import type {Appearance, ColorScheme, DefaultBrowserState, ImportItem, ImportSource, PinState, PrivacyRow, PrivacySetting, Shortcut} from './welcome.mojom-webui.js';

export interface WelcomeBrowserProxy {
  // Events from the browser: OnThemeChanged, OnImportProgress.
  callbackRouter: PageCallbackRouter;

  getDefaultBrowserState(): Promise<DefaultBrowserState>;
  // Opens the system settings; resolves with the state once Settings
  // reported a change or gave up waiting (null when the row is not offered).
  makeDefault(): Promise<DefaultBrowserState|null>;
  // Replaces this page with a new tab page.
  startBrowsing(): void;

  getImportSources(): Promise<ImportSource[]>;
  startImport(sourceId: number, items: ImportItem[]): void;
  openPasswordFileImport(): void;

  getAppearance(): Promise<Appearance>;
  setColorScheme(colorScheme: ColorScheme): void;
  setWindowTint(windowTint: number): void;

  getPrivacyState(): Promise<PrivacyRow[]>;
  setPrivacySetting(setting: PrivacySetting, enabled: boolean): void;

  getPinState(): Promise<PinState>;
  pinToTaskbar(): Promise<boolean>;

  getShortcuts(): Promise<Shortcut[]>;
}

export class WelcomeBrowserProxyImpl implements WelcomeBrowserProxy {
  callbackRouter: PageCallbackRouter = new PageCallbackRouter();
  private handler_: PageHandlerRemote = new PageHandlerRemote();

  constructor() {
    PageHandlerFactory.getRemote().createPageHandler(
        this.callbackRouter.$.bindNewPipeAndPassRemote(),
        this.handler_.$.bindNewPipeAndPassReceiver());
  }

  async getDefaultBrowserState(): Promise<DefaultBrowserState> {
    const {state} = await this.handler_.getDefaultBrowserState();
    return state;
  }

  async makeDefault(): Promise<DefaultBrowserState|null> {
    const {state} = await this.handler_.makeDefault();
    return state;
  }

  startBrowsing() {
    this.handler_.startBrowsing();
  }

  async getImportSources(): Promise<ImportSource[]> {
    const {sources} = await this.handler_.getImportSources();
    return sources;
  }

  startImport(sourceId: number, items: ImportItem[]) {
    this.handler_.startImport(sourceId, items);
  }

  openPasswordFileImport() {
    this.handler_.openPasswordFileImport();
  }

  async getAppearance(): Promise<Appearance> {
    const {appearance} = await this.handler_.getAppearance();
    return appearance;
  }

  setColorScheme(colorScheme: ColorScheme) {
    this.handler_.setColorScheme(colorScheme);
  }

  setWindowTint(windowTint: number) {
    this.handler_.setWindowTint(windowTint);
  }

  async getPrivacyState(): Promise<PrivacyRow[]> {
    const {rows} = await this.handler_.getPrivacyState();
    return rows;
  }

  setPrivacySetting(setting: PrivacySetting, enabled: boolean) {
    this.handler_.setPrivacySetting(setting, enabled);
  }

  async getPinState(): Promise<PinState> {
    const {state} = await this.handler_.getPinState();
    return state;
  }

  async pinToTaskbar(): Promise<boolean> {
    const {pinned} = await this.handler_.pinToTaskbar();
    return pinned;
  }

  async getShortcuts(): Promise<Shortcut[]> {
    const {shortcuts} = await this.handler_.getShortcuts();
    return shortcuts;
  }

  static getInstance(): WelcomeBrowserProxy {
    return instance || (instance = new WelcomeBrowserProxyImpl());
  }

  static setInstance(obj: WelcomeBrowserProxy) {
    instance = obj;
  }
}

let instance: WelcomeBrowserProxy|null = null;
