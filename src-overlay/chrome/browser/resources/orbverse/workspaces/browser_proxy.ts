// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

import {PageCallbackRouter, PageHandlerFactory, PageHandlerRemote} from './workspaces.mojom-webui.js';

export class WorkspacesBrowserProxy {
  callbackRouter: PageCallbackRouter;
  handler: PageHandlerRemote;

  constructor() {
    this.callbackRouter = new PageCallbackRouter();
    this.handler = new PageHandlerRemote();
    PageHandlerFactory.getRemote().createPageHandler(
        this.callbackRouter.$.bindNewPipeAndPassRemote(),
        this.handler.$.bindNewPipeAndPassReceiver());
  }

  static getInstance(): WorkspacesBrowserProxy {
    return instance || (instance = new WorkspacesBrowserProxy());
  }
}

let instance: WorkspacesBrowserProxy|null = null;
