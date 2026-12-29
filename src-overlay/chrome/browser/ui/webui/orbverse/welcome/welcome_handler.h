// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/shell_integration.h"
#include "chrome/browser/ui/webui/orbverse/welcome/welcome.mojom.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/receiver.h"

namespace content {
class WebContents;
}  // namespace content

namespace orbverse::welcome {

// Mojo handler of chrome://welcome (welcome.mojom). Pressing "Make default"
// here uses up the later one-time startup bubble
// (chrome/browser/orbverse/default_browser/prompt_policy.h).
class WelcomePageHandler : public mojom::PageHandler {
 public:
  WelcomePageHandler(mojo::PendingReceiver<mojom::PageHandler> receiver,
                     content::WebContents* web_contents);
  WelcomePageHandler(const WelcomePageHandler&) = delete;
  WelcomePageHandler& operator=(const WelcomePageHandler&) = delete;
  ~WelcomePageHandler() override;

  // mojom::PageHandler:
  void GetDefaultBrowserState(
      GetDefaultBrowserStateCallback callback) override;
  void MakeDefault(MakeDefaultCallback callback) override;
  void StartBrowsing() override;
  void GetAdblockEnabled(GetAdblockEnabledCallback callback) override;
  void SetAdblockEnabled(bool enabled) override;

 private:
  void OnDefaultBrowserState(
      base::OnceCallback<void(mojom::DefaultBrowserStatePtr)> callback,
      shell_integration::DefaultWebClientState state);

  mojo::Receiver<mojom::PageHandler> receiver_;
  raw_ptr<content::WebContents> web_contents_;
  base::WeakPtrFactory<WelcomePageHandler> weak_ptr_factory_{this};
};

}  // namespace orbverse::welcome

#endif  // CHROME_BROWSER_UI_WEBUI_ORBVERSE_WELCOME_WELCOME_HANDLER_H_
