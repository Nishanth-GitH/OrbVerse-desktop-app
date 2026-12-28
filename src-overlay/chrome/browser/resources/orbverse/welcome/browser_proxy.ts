// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// chrome.send bridge to WelcomeHandler
// (chrome/browser/ui/webui/orbverse/welcome).

import {sendWithPromise} from 'chrome://resources/js/cr.js';

export interface DefaultBrowserState {
  isDefault: boolean;
  // False for an install mode that can never be the default, or when a
  // policy controls the default browser setting: the row is hidden.
  canBeDefault: boolean;
}

export interface WelcomeBrowserProxy {
  getDefaultBrowserState(): Promise<DefaultBrowserState>;
  // Opens the system settings; resolves with the state once Settings
  // reported a change or gave up waiting (null when the row is not offered).
  makeDefault(): Promise<DefaultBrowserState|null>;
  // Replaces this page with a new tab page.
  startBrowsing(): Promise<void>;
  // The ad blocker's global switch (on by default).
  getAdblockEnabled(): Promise<boolean>;
  setAdblockEnabled(enabled: boolean): Promise<void>;
}

export class WelcomeBrowserProxyImpl implements WelcomeBrowserProxy {
  getDefaultBrowserState(): Promise<DefaultBrowserState> {
    return sendWithPromise('getDefaultBrowserState');
  }

  makeDefault(): Promise<DefaultBrowserState|null> {
    return sendWithPromise('makeDefault');
  }

  startBrowsing(): Promise<void> {
    return sendWithPromise('startBrowsing');
  }

  getAdblockEnabled(): Promise<boolean> {
    return sendWithPromise('getAdblockEnabled');
  }

  setAdblockEnabled(enabled: boolean): Promise<void> {
    return sendWithPromise('setAdblockEnabled', enabled);
  }

  static getInstance(): WelcomeBrowserProxy {
    return instance || (instance = new WelcomeBrowserProxyImpl());
  }

  static setInstance(obj: WelcomeBrowserProxy) {
    instance = obj;
  }
}

let instance: WelcomeBrowserProxy|null = null;
