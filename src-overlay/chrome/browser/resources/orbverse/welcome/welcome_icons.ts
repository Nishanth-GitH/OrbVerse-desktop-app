// Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
// Proprietary and confidential. Use, copying or distribution requires
// written permission. See the LICENSE file.

// Lucide icons (ISC licence, lucide-static 1.96.0) used by the onboarding,
// drawn with a 1.5 stroke in currentColor like the rest of Orbverse, and the
// Orbverse logo (design/logo/orbverse-icon.svg) for the Hello step.

import {html} from '//resources/lit/v3_0/lit.rollup.js';

export type IconName = 'check'|'chevron-left'|'circle'|'circle-check'|
    'fingerprint'|'globe'|'hand'|'link-2-off'|'loader-circle'|'lock'|'pin'|
    'shield';

// An inline Lucide icon, `size` px square, hidden from screen readers (the
// control around it carries the meaning). Each icon is one whole <svg> in its
// own template: Lit parses a template as HTML, so SVG children must sit
// inside their <svg> in the same template.
export function icon(name: IconName, size: number, extraClass: string = '') {
  const cls = `icon ${extraClass}`;
  // clang-format off
  switch (name) {
    case 'check':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M20 6 9 17l-5-5"></path>
      </svg>`;
    case 'chevron-left':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="m15 18-6-6 6-6"></path>
      </svg>`;
    case 'circle':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <circle cx="12" cy="12" r="10"></circle>
      </svg>`;
    case 'circle-check':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <circle cx="12" cy="12" r="10"></circle>
        <path d="m16 9-5.5 5.5L8 12"></path>
      </svg>`;
    case 'fingerprint':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M12 10a2 2 0 0 0-2 2c0 1.02-.1 2.51-.26 4"></path>
        <path d="M14 13.12c0 2.38 0 6.38-1 8.88"></path>
        <path d="M17.29 21.02c.12-.6.43-2.3.5-3.02"></path>
        <path d="M2 12a10 10 0 0 1 18-6"></path>
        <path d="M2 16h.01"></path>
        <path d="M21.8 16c.2-2 .131-5.354 0-6"></path>
        <path d="M5 19.5C5.5 18 6 15 6 12a6 6 0 0 1 .34-2"></path>
        <path d="M8.65 22c.21-.66.45-1.32.57-2"></path>
        <path d="M9 6.8a6 6 0 0 1 9 5.2v2"></path>
      </svg>`;
    case 'globe':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <circle cx="12" cy="12" r="10"></circle>
        <path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"></path>
        <path d="M2 12h20"></path>
      </svg>`;
    case 'hand':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M18 11V6a2 2 0 0 0-2-2 2 2 0 0 0-2 2"></path>
        <path d="M14 10V4a2 2 0 0 0-2-2 2 2 0 0 0-2 2v2"></path>
        <path d="M10 10.5V6a2 2 0 0 0-2-2 2 2 0 0 0-2 2v8"></path>
        <path d="M18 8a2 2 0 1 1 4 0v6a8 8 0 0 1-8 8h-2c-2.8 0-4.5-.86-5.99-2.34l-3.6-3.6a2 2 0 0 1 2.83-2.82L7 15"></path>
      </svg>`;
    case 'link-2-off':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M9 17H7A5 5 0 0 1 7 7"></path>
        <path d="M15 7h2a5 5 0 0 1 4 8"></path>
        <line x1="8" x2="12" y1="12" y2="12"></line>
        <line x1="2" x2="22" y1="2" y2="22"></line>
      </svg>`;
    case 'loader-circle':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M21 12a9 9 0 1 1-6.219-8.56"></path>
      </svg>`;
    case 'lock':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <rect width="18" height="11" x="3" y="11" rx="2" ry="2">
        </rect><path d="M7 11V7a5 5 0 0 1 10 0v4"></path>
      </svg>`;
    case 'pin':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M12 17v5"></path>
        <path d="M9 10.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24V16a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-.76a2 2 0 0 0-1.11-1.79l-1.78-.9A2 2 0 0 1 15 10.76V7a1 1 0 0 1 1-1 2 2 0 0 0 0-4H8a2 2 0 0 0 0 4 1 1 0 0 1 1 1z"></path>
      </svg>`;
    case 'shield':
      return html`<svg class="${cls}" width="${size}" height="${size}"
          viewBox="0 0 24 24" aria-hidden="true">
        <path d="M20 13c0 5-3.5 7.5-7.66 8.95a1 1 0 0 1-.67-.01C7.5 20.5 4 18 4 13V6a1 1 0 0 1 1-1c2 0 4.5-1.2 6.24-2.72a1.17 1.17 0 0 1 1.52 0C14.51 3.81 17 5 19 5a1 1 0 0 1 1 1z"></path>
      </svg>`;
  }
  // clang-format on
}

// The Orbverse logo at 72 px: the ring draws along its own path, then the dot
// settles (docs/ONBOARDING-PLAN.md, step 1). Same path, mask and colours as
// design/logo/orbverse-icon.svg.
export function logo() {
  // clang-format off
  return html`<svg class="logo" width="72" height="72" viewBox="0 0 120 120"
      aria-hidden="true">
    <defs>
      <mask id="logoMask">
        <rect width="120" height="120" fill="#fff"></rect>
        <circle cx="81" cy="23.63" r="13" fill="#000"></circle>
      </mask>
    </defs>
    <path class="logo-ring" mask="url(#logoMask)" pathLength="1"
        d="M101.36 52.71A42 42 0 1 1 81.00 23.63" fill="none"
        stroke="#0E7AFF" stroke-width="12" stroke-linecap="round"></path>
    <circle class="logo-dot" cx="81" cy="23.63" r="10" fill="#858585"></circle>
  </svg>`;
  // clang-format on
}
