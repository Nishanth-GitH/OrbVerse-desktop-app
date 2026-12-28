// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Shared constants and formatting for chrome://adblock.

// orbverse_adblock::ListGroup.
export enum ListGroup {
  ADS = 0,
  TRACKERS = 1,
  HARMFUL = 2,
  COOKIE_NOTICES = 3,
  ANNOYANCES = 4,
  URL_TRACKING = 5,
  REGIONAL = 6,
  ORBVERSE = 7,
}

export enum View {
  MAIN = 'main',
  RULES = 'rules',
  INTERNALS = 'internals',
}

export interface GroupRow {
  group: ListGroup;
  title: string;
  // Shown when the group is off (and before its lists are known).
  description: string;
}

// Settings order (AdblockSettings.png).
export const GROUPS: GroupRow[] = [
  {group: ListGroup.ADS, title: 'Ads', description: 'Ads on every site'},
  {
    group: ListGroup.TRACKERS,
    title: 'Trackers',
    description: 'Scripts and pixels that follow you between sites',
  },
  {
    group: ListGroup.COOKIE_NOTICES,
    title: 'Cookie notices',
    description: 'Cookie banners and consent pop-ups',
  },
  {
    group: ListGroup.HARMFUL,
    title: 'Harmful sites',
    description: 'Known malware, scam and resource-abuse sites',
  },
  {
    group: ListGroup.ANNOYANCES,
    title: 'Annoyances',
    description: 'Newsletter boxes, chat bubbles, social buttons',
  },
  {
    group: ListGroup.URL_TRACKING,
    title: 'Tracking in links',
    description: 'Takes tracking parts out of addresses',
  },
];

const DAY_MS = 24 * 60 * 60 * 1000;

export function formatCount(n: number): string {
  return Math.round(n).toLocaleString('en-GB');
}

export function formatDate(ms: number): string {
  return new Date(ms).toLocaleDateString(
      'en-GB', {day: 'numeric', month: 'short'});
}

export function formatAgo(ms: number, now: number = Date.now()): string {
  const diff = Math.max(0, now - ms);
  const minutes = Math.floor(diff / 60000);
  if (minutes < 1) {
    return 'just now';
  }
  if (minutes < 60) {
    return minutes === 1 ? '1 minute ago' : `${minutes} minutes ago`;
  }
  const hours = Math.floor(minutes / 60);
  if (hours < 24) {
    return hours === 1 ? '1 hour ago' : `${hours} hours ago`;
  }
  const days = Math.floor(diff / DAY_MS);
  return days === 1 ? 'yesterday' : `${days} days ago`;
}

// A short plain-language description of one filter rule (AdblockRules.png).
export function describeRule(rule: string): string {
  const r = rule.trim();
  if (r.startsWith('!')) {
    return 'A note';
  }
  if (r.includes('##+js(')) {
    return 'Runs a fix on one site';
  }
  if (r.includes('#@#')) {
    return 'Shows a part of a page again';
  }
  const hide = r.indexOf('##');
  if (hide >= 0) {
    return hide === 0 ? 'Hides a part of every page' : 'Hides one part of a page';
  }
  if (r.startsWith('@@')) {
    return /\$(.*,)?script\b/.test(r) ? 'Lets one site\u2019s scripts through' :
                                        'Lets matching requests through';
  }
  if (/^\|\|[^/^*]+\^(\$.*)?$/.test(r)) {
    return 'Blocks a server everywhere';
  }
  return 'Blocks matching addresses';
}
