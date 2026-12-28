// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// chrome.send bridge to SpeedReportHandler
// (chrome/browser/ui/webui/orbverse/speed_report). Everything stays on this
// PC: the handler only reads local data.

import {sendWithPromise} from 'chrome://resources/js/cr.js';

export interface TabRow {
  title: string;
  host: string;
  bytes: number;
  canKeepAwake?: boolean;
  keptAwake?: boolean;
}

export interface SpeedReport {
  startup: {
    windowFirstPaintMs: number|null,
    firstPageNonEmptyPaintMs: number|null,
  };
  pageLoads: {
    fcpMeanMs: number|null,
    lcpMeanMs: number|null,
    count: number,
  };
  memory: {
    tabCount: number,
    awakeTabCount: number,
    measuredTabCount: number,
    awakeBytes: number,
    topTabs: TabRow[],
  };
  sleeping: {
    count: number,
    freedBytes: number,
    memorySaverOn: boolean,
    tabs: TabRow[],
    keptAwakeSites: string[],
  };
  adblock: {
    available: boolean,
    week?: number,
    ads?: number,
    trackers?: number,
    cookieNotices?: number,
    sinceMs?: number,
  };
}

export interface SpeedReportBrowserProxy {
  getSpeedReport(): Promise<SpeedReport>;
  refreshTabMemory(): Promise<void>;
  setKeepAwake(host: string, keepAwake: boolean): Promise<void>;
}

export class SpeedReportBrowserProxyImpl implements SpeedReportBrowserProxy {
  getSpeedReport(): Promise<SpeedReport> {
    return sendWithPromise('getSpeedReport');
  }

  refreshTabMemory(): Promise<void> {
    return sendWithPromise('refreshTabMemory');
  }

  setKeepAwake(host: string, keepAwake: boolean): Promise<void> {
    return sendWithPromise('setKeepAwake', host, keepAwake);
  }

  static getInstance(): SpeedReportBrowserProxy {
    return instance || (instance = new SpeedReportBrowserProxyImpl());
  }

  static setInstance(obj: SpeedReportBrowserProxy) {
    instance = obj;
  }
}

let instance: SpeedReportBrowserProxy|null = null;
