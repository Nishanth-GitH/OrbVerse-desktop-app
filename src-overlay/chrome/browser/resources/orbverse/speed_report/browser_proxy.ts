// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Mojo bridge to SpeedReportPageHandler
// (chrome/browser/ui/webui/orbverse/speed_report/speed_report.mojom).
// Everything stays on this PC: the handler only reads local data.

import type {PageHandlerInterface} from './speed_report.mojom-webui.js';
import {PageHandlerFactory, PageHandlerRemote} from './speed_report.mojom-webui.js';

export class SpeedReportBrowserProxy {
  handler: PageHandlerInterface;

  constructor(handler: PageHandlerInterface) {
    this.handler = handler;
  }

  static getInstance(): SpeedReportBrowserProxy {
    if (!instance) {
      const handler = new PageHandlerRemote();
      PageHandlerFactory.getRemote().createPageHandler(
          handler.$.bindNewPipeAndPassReceiver());
      instance = new SpeedReportBrowserProxy(handler);
    }
    return instance;
  }

  static setInstance(obj: SpeedReportBrowserProxy) {
    instance = obj;
  }
}

let instance: SpeedReportBrowserProxy|null = null;
