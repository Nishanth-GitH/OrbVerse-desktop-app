// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Mojo bridge to WelcomePageHandler (welcome.mojom,
// chrome/browser/ui/webui/orbverse/welcome).

import {PageHandlerFactory, PageHandlerRemote} from './welcome.mojom-webui.js';
import type {DefaultBrowserState} from './welcome.mojom-webui.js';

export interface WelcomeBrowserProxy {
  getDefaultBrowserState(): Promise<DefaultBrowserState>;
  // Opens the system settings; resolves with the state once Settings
  // reported a change or gave up waiting (null when the row is not offered).
  makeDefault(): Promise<DefaultBrowserState|null>;
  // Replaces this page with a new tab page.
  startBrowsing(): void;
  // The ad blocker's global switch (on by default).
  getAdblockEnabled(): Promise<boolean>;
  setAdblockEnabled(enabled: boolean): void;
}

export class WelcomeBrowserProxyImpl implements WelcomeBrowserProxy {
  private handler_: PageHandlerRemote;

  constructor() {
    this.handler_ = new PageHandlerRemote();
    PageHandlerFactory.getRemote().createPageHandler(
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

  async getAdblockEnabled(): Promise<boolean> {
    const {enabled} = await this.handler_.getAdblockEnabled();
    return enabled;
  }

  setAdblockEnabled(enabled: boolean) {
    this.handler_.setAdblockEnabled(enabled);
  }

  static getInstance(): WelcomeBrowserProxy {
    return instance || (instance = new WelcomeBrowserProxyImpl());
  }

  static setInstance(obj: WelcomeBrowserProxy) {
    instance = obj;
  }
}

let instance: WelcomeBrowserProxy|null = null;
