#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Generate the patches/orbverse/icons/ patches that turn Chromium's own
vector icons into Lucide icons.

Owner rule (docs/DESIGN.md "Icons"): the browser UI uses only Lucide icons.
Instead of changing every caller, each upstream .icon file listed in MAPPING
gets its whole content replaced by the Lucide drawing, so every user of e.g.
vector_icons::kSearchIcon or kZoomPlusChromeRefreshOldIcon draws Lucide.

Conversion (same as src-overlay/components/vector_icons/orbverse/*.icon):
Lucide's 24 px grid, stroke 1.5, round caps and joins. The drawing is scaled
to the replaced icon's smallest canvas (its default size), so callers that
use the default size keep their layout; the stroke scales with it (1.5 at
24 = 1.0 at 16). FLIPS_IN_RTL is kept where the upstream icon has it.

Usage:
  scripts/lucide_icons.py --lucide DIR [--cache DIR] [--out patches/orbverse/icons]
DIR is lucide-static's icons/ folder (npm lucide-static@1.96.0). Upstream
icon files are fetched from raw.githubusercontent.com at the pinned version
and cached in --cache.
"""

import argparse
import difflib
import re
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LUCIDE_VERSION = '1.96.0'
STROKE = 1.5
RAW = 'https://raw.githubusercontent.com/chromium/chromium/{version}/{path}'

V = 'components/vector_icons/'
C = 'chrome/app/vector_icons/'
O = 'components/omnibox/browser/vector_icons/'
U = 'ui/views/vector_icons/'
M = 'components/media_message_center/vector_icons/'

# Lucide name -> upstream icon files (without .icon). A trailing '*' on the
# Lucide name fills the shape under the stroke (active star).
MAPPING = {
    # Toolbar and navigation.
    'arrow-left': [V + 'back_arrow_chrome_refresh_old', V + 'back_arrow_old',
                   V + 'arrow_back', V + 'arrow_back_chrome_refresh_old',
                   V + 'arrow_back_old'],
    'arrow-right': [V + 'forward_arrow_chrome_refresh_old',
                    V + 'forward_arrow_old', V + 'arrow_forward',
                    C + 'arrow_forward_old'],
    'rotate-cw': [V + 'reload_chrome_refresh_old', V + 'refresh',
                  V + 'forward_10', V + 'forward_10_old'],
    'rotate-ccw': [V + 'replay', V + 'replay_old', V + 'replay_10',
                   V + 'replay_10_old'],
    'house': [C + 'navigate_home_chrome_refresh_old', V + 'home'],
    'ellipsis': [C + 'browser_tools_chrome_refresh_old',
                 C + 'browser_tools_old',
                 C + 'browser_tools_update_chrome_refresh_old',
                 U + 'more_horiz'],
    'ellipsis-vertical': [C + 'more_vert'],
    'puzzle': [V + 'extension_chrome_refresh_old', V + 'extension_old',
               V + 'extension_filled', V + 'chrome_extension',
               O + 'extension_app_old'],
    'download': [C + 'download_toolbar_button_chrome_refresh_old',
                 C + 'download_toolbar_button_old',
                 C + 'download_in_progress_chrome_refresh_old',
                 V + 'download', V + 'file_download_chrome_refresh_old',
                 V + 'file_download_old'],
    'circle-user-round': [C + 'user_account_avatar_refresh_old',
                          C + 'user_account_avatar_old',
                          C + 'person_filled_padded_small_old',
                          V + 'account_circle',
                          V + 'account_circle_chrome_refresh_old',
                          V + 'account_circle_old'],
    'user-round': [C + 'person_filled'],
    'user-round-plus': [C + 'person_add'],
    'users': [C + 'people_group_old'],
    'music': [C + 'media_toolbar_button_chrome_refresh_old'],
    'chevron-down': [C + 'tab_search_tab_strip_old', V + 'keyboard_arrow_down',
                     C + 'keyboard_arrow_down',
                     C + 'keyboard_arrow_down_chrome_refresh_old',
                     C + 'keyboard_arrow_down_old', V + 'caret_down_old',
                     V + 'expand_more_old', U + 'arrow_drop_down',
                     U + 'arrow_drop_down_old'],
    'chevron-up': [V + 'keyboard_arrow_up',
                   C + 'keyboard_arrow_up_chrome_refresh_old',
                   C + 'keyboard_arrow_up_old', V + 'caret_up_old',
                   U + 'arrow_drop_up'],
    'chevron-left': [C + 'keyboard_arrow_left'],
    'chevron-right': [C + 'keyboard_arrow_right',
                      V + 'keyboard_arrow_right_flippable',
                      C + 'chevron_right', C + 'chevron_right_chrome_refresh_old',
                      C + 'chevron_right_old', M + 'chevron_right',
                      M + 'chevron_right_old',
                      V + 'submenu_arrow_chrome_refresh_old',
                      V + 'submenu_arrow_old'],
    'chevrons-right': [C + 'keyboard_double_arrow_right',
                       C + 'overflow_button_old',
                       C + 'bookmarkbar_overflow_refresh_old'],
    'chevrons-down': [C + 'keyboard_double_arrow_down'],
    'chevrons-up': [C + 'keyboard_double_arrow_up'],
    # Address bar: location icon, page actions, suggestions.
    'lock': [V + 'lock', V + 'https_valid_old',
             O + 'secure_page_info_chrome_refresh_old'],
    'sliders-horizontal': [O + 'page_info_custom', V + 'tune'],
    'info': [O + 'http_chrome_refresh_old', V + 'info', V + 'info_refresh_old',
             U + 'info', U + 'info_chrome_refresh_old', U + 'info_old'],
    'triangle-alert': [V + 'not_secure_warning_chrome_refresh_old',
                       V + 'not_secure_warning_old', V + 'warning',
                       V + 'warning_old', V + 'warning_filled'],
    'octagon-alert': [V + 'dangerous_chrome_refresh_old', V + 'dangerous_old',
                      V + 'dangerous_filled'],
    # The omnibox product icons (chrome_product, product_chrome_refresh_old)
    # are the Orbverse mark from branding/overlay, so they are not mapped here.
    'circle-dot': [V + 'radio_button_checked', V + 'radio_button_checked_old'],
    'search': [V + 'search', V + 'search_chrome_refresh_old', V + 'search_old',
               C + 'search_menu_old'],
    'sparkles': [O + 'spark', O + 'search_spark', O + 'search_spark_old'],
    'star': [O + 'star', O + 'star_chrome_refresh_old', C + 'star',
             V + 'star_old'],
    'star*': [O + 'star_active_chrome_refresh_old', V + 'star_filled'],
    'zoom-in': [C + 'zoom_plus_chrome_refresh_old', C + 'zoom_in',
                C + 'zoom_in_old'],
    'zoom-out': [C + 'zoom_minus_chrome_refresh_old', C + 'zoom_minus_old',
                 C + 'zoom_out'],
    'eye-off': [U + 'eye_crossed_refresh_old', U + 'eye_crossed_old',
                U + 'visibility_off', U + 'visibility_off_filled'],
    'eye': [U + 'eye_refresh_old', U + 'eye_old', U + 'visibility',
            U + 'visibility_filled'],
    'monitor-down': [C + 'install_desktop_chrome_refresh_old',
                     V + 'install_desktop', V + 'install_desktop_old'],
    'monitor-x': [V + 'install_desktop_off_custom'],
    'languages': [V + 'g_translate', C + 'g_translate', C + 'translate_old'],
    'share-2': [O + 'share', O + 'share_chrome_refresh_old',
                O + 'share_win_chrome_refresh_old', O + 'share_windows',
                O + 'share_linux_chrome_refresh_old'],
    'share': [O + 'ios_share', O + 'share_mac_chrome_refresh_old'],
    'qr-code': [C + 'qr_code', C + 'qr_code_chrome_refresh_old'],
    'send': [V + 'send'],
    'key-round': [C + 'key_old', C + 'vpn_key_filled', V + 'password_manager',
                  V + 'password_manager_old'],
    'credit-card': [C + 'credit_card', C + 'credit_card_chrome_refresh_old'],
    'map-pin': [V + 'location_on', V + 'location_on_old',
                V + 'location_on_chrome_refresh_old'],
    'map-pin-off': [V + 'location_off', V + 'location_off_chrome_refresh_old'],
    'external-link': [C + 'open_in_new_chrome_refresh_old',
                      C + 'open_in_new_old', U + 'open_in_new',
                      V + 'open_in_new_flippable',
                      V + 'launch_chrome_refresh_old', V + 'launch_old',
                      U + 'launch_old'],
    'text-search': [O + 'find_in_page', O + 'find_in_page_chrome_refresh_old'],
    'book-open': [C + 'menu_book', C + 'menu_book_chrome_refresh_old'],
    'bookmark': [O + 'bookmark_chrome_refresh_old',
                 C + 'bookmarks_side_panel_old',
                 C + 'bookmarks_side_panel_refresh_old'],
    'file': [O + 'page_chrome_refresh_old'],
    'trending-up': [O + 'trending_up', O + 'trending_up_chrome_refresh_old'],
    'app-window': [O + 'tab', U + 'tab', O + 'switch_cr2023_old',
                   C + 'move_group_to_new_window_refresh_old', C + 'move_group',
                   V + 'select_window', V + 'select_window_chrome_refresh_old',
                   V + 'select_window_old'],
    'corner-down-right': [O + 'subdirectory_arrow_right',
                          O + 'subdirectory_arrow_right_old'],
    'calculator': [O + 'calculator_chrome_refresh_old',
                   O + 'answer_calculator_old'],
    'hat-glasses': [O + 'incognito', O + 'incognito_cr2023_old',
                    C + 'incognito', C + 'incognito_old',
                    C + 'incognito_refresh_menu_old', U + 'incognito',
                    U + 'new_incognito_window_old'],
    'history': [V + 'history', V + 'history_chrome_refresh_old',
                V + 'history_old', O + 'journeys_chrome_refresh_old',
                O + 'journeys_old'],
    # Site permissions, content settings, tab alerts.
    'video': [V + 'videocam', V + 'videocam_old',
              V + 'videocam_chrome_refresh_old', V + 'videocam_filled'],
    'video-off': [V + 'videocam_off', V + 'videocam_off_chrome_refresh_old'],
    'mic': [V + 'mic', V + 'mic_old', V + 'mic_chrome_refresh_old',
            V + 'mic_filled'],
    'mic-off': [V + 'mic_off', V + 'mic_off_chrome_refresh_old'],
    'bell': [V + 'notifications', V + 'notifications_old',
             V + 'notifications_chrome_refresh_old', V + 'notifications_filled'],
    'bell-off': [V + 'notifications_off',
                 V + 'notifications_off_chrome_refresh_old'],
    'cookie': [V + 'cookie', V + 'cookie_chrome_refresh_old'],
    'code-xml': [V + 'code', V + 'code_old', V + 'code_chrome_refresh_old'],
    'image': [V + 'photo', V + 'photo_old', V + 'photo_chrome_refresh_old',
              V + 'photo_filled'],
    'image-off': [V + 'photo_off_chrome_refresh_old', V + 'hide_image'],
    'usb': [V + 'usb', V + 'usb_old', V + 'usb_chrome_refresh_old'],
    'bluetooth': [V + 'bluetooth', V + 'bluetooth_old',
                  V + 'bluetooth_chrome_refresh_old'],
    'bluetooth-off': [V + 'bluetooth_disabled',
                      V + 'bluetooth_off_chrome_refresh_old'],
    'bluetooth-connected': [V + 'bluetooth_connected',
                            V + 'bluetooth_connected_old'],
    'bluetooth-searching': [V + 'bluetooth_searching',
                            V + 'bluetooth_scanning_chrome_refresh_old',
                            V + 'bluetooth_scanning_old'],
    'volume-2': [V + 'volume_up', V + 'volume_up_old',
                 V + 'volume_up_chrome_refresh_old', V + 'volume_up_filled'],
    'volume-x': [V + 'volume_off', V + 'volume_off_chrome_refresh_old'],
    'refresh-cw': [V + 'sync', V + 'sync_old', V + 'sync_chrome_refresh_old'],
    'refresh-cw-off': [V + 'sync_disabled', V + 'sync_off_chrome_refresh_old'],
    'settings': [V + 'settings', V + 'settings_chrome_refresh_old',
                 C + 'settings_menu_old'],
    'link': [V + 'link', C + 'link_chrome_refresh_old', V + 'protocol_handler',
             V + 'protocol_handler_old',
             V + 'protocol_handler_chrome_refresh_old'],
    'unlink': [V + 'protocol_handler_off',
               V + 'protocol_handler_off_chrome_refresh_old'],
    'clipboard': [V + 'content_paste', V + 'content_paste_old',
                  C + 'paste_menu_old'],
    'clipboard-x': [V + 'content_paste_off', V + 'content_paste_off_old'],
    'copy': [V + 'content_copy', C + 'copy_menu_old'],
    'scissors': [C + 'content_cut', C + 'cut_menu_old'],
    'picture-in-picture-2': [V + 'picture_in_picture',
                             V + 'picture_in_picture_old',
                             V + 'picture_in_picture_alt',
                             V + 'picture_in_picture_alt_old', M + 'pip',
                             M + 'media_enter_pip_old'],
    'picture-in-picture': [M + 'pip_exit', M + 'media_exit_pip_old',
                           V + 'pip_exit', V + 'pip_exit_old'],
    'image-down': [V + 'video_frame_save'],
    'printer': [V + 'print', V + 'printer_old', C + 'print_menu_old'],
    'monitor': [V + 'desktop_windows', V + 'desktop_windows_old'],
    'monitor-smartphone': [V + 'devices', V + 'devices_old',
                           C + 'devices_chrome_refresh_old'],
    'cast': [V + 'cast', V + 'cast_old', C + 'cast_chrome_refresh_old',
             M + 'cast', M + 'media_cast_start_old'],
    'database': [V + 'database', V + 'database_old'],
    'gamepad-2': [V + 'videogame_asset', V + 'videogame_asset_old',
                  V + 'videogame_asset_chrome_refresh_old',
                  V + 'videogame_asset_filled'],
    'frame': [V + 'iframe', V + 'iframe_old'],
    'activity': [V + 'sensors', V + 'sensors_old',
                 V + 'sensors_chrome_refresh_old'],
    'piano': [V + 'piano', V + 'midi_chrome_refresh_old', V + 'midi_old'],
    'megaphone': [V + 'ads_chrome_refresh_old', V + 'ad'],
    'megaphone-off': [V + 'ads_off_chrome_refresh_old', V + 'ad_off'],
    'building-2': [V + 'domain', O + 'enterprise_old'],
    'store': [V + 'storefront', V + 'storefront_old'],
    'headphones': [V + 'headphones', V + 'headset_old'],
    'speaker': [C + 'speaker', C + 'speaker_old'],
    'tv': [C + 'tv', C + 'tv_old'],
    # Common controls: close, add, check, edit, pins, media.
    'x': [C + 'navigate_stop_chrome_refresh_old', V + 'close',
          V + 'close_chrome_refresh_old', V + 'close_rounded_old',
          V + 'close_small', V + 'close_small_old',
          C + 'close_tab_chrome_refresh_old', C + 'tab_close',
          C + 'tab_close_normal_old', C + 'close_weight500_custom',
          U + 'close', U + 'close_old',
          U + 'ic_close_old', U + 'menu_close_custom', O + 'clear_old'],
    'plus': [V + 'add_2', V + 'add_old', V + 'add_weight500_custom',
             C + 'add', C + 'add_chrome_refresh_old',
             C + 'zoom_plus_menu_refresh_old', U + 'new_tab_old'],
    'minus': [C + 'remove', C + 'remove_old', C + 'zoom_minus_menu_refresh_old'],
    'check': [U + 'check', U + 'check_small', U + 'menu_check_old',
              C + 'check_old'],
    'circle-x': [U + 'cancel'],
    'pencil': [V + 'edit', V + 'edit_chrome_refresh_old'],
    'trash-2': [U + 'delete', C + 'trash_can_refresh_old', U + 'uninstall_old',
                C + 'delete', C + 'delete_old'],
    # Tab group editor bubble.
    'square-plus': [C + 'new_tab_in_group_refresh_old', C + 'library_add'],
    'square-x': [C + 'close_group_refresh_old'],
    'ungroup': [C + 'ungroup', C + 'ungroup_refresh_old'],
    'focus': [C + 'filter_tilt_shift'],
    'globe': [V + 'globe', V + 'globe_old', O + 'public'],
    'pin': [U + 'keep', U + 'keep_filled', C + 'keep_old', U + 'pin_old'],
    'pin-off': [C + 'keep_off', C + 'keep_off_old', U + 'unpin_old'],
    'maximize': [C + 'fullscreen', C + 'fullscreen_old',
                 C + 'fullscreen_refresh_old'],
    'minimize': [C + 'contract'],
    'message-square-warning': [V + 'feedback', V + 'feedback_old'],
    'circle-help': [C + 'help_custom', C + 'help_menu_old'],
    'log-out': [C + 'exit_menu_old', C + 'exit_to_app'],
    'gauge': [C + 'performance_old', C + 'performance_speedometer_old',
              C + 'speed'],
    'terminal': [C + 'developer_tools_old'],
    'shield': [V + 'shield', C + 'security', C + 'security_old'],
    'arrow-up': [C + 'arrow_upward', C + 'arrow_upward_old'],
    'arrow-down': [V + 'arrow_downward', C + 'arrow_downward_old'],
    'play': [V + 'play_arrow', V + 'play_arrow_old',
             V + 'play_arrow_chrome_refresh_old', M + 'play_arrow_filled',
             M + 'play_arrow_old', V + 'play_arrow_filled_flippable'],
    'pause': [M + 'pause_filled', M + 'pause_old', V + 'pause',
              V + 'pause_chrome_refresh_old', V + 'pause_filled',
              V + 'pause_old'],
    'skip-forward': [M + 'skip_next_filled', M + 'media_next_track_old',
                     V + 'skip_next', V + 'skip_next_filled',
                     V + 'skip_next_old'],
    'skip-back': [M + 'skip_previous_filled', M + 'media_previous_track_old',
                  V + 'skip_previous', V + 'skip_previous_filled',
                  V + 'skip_previous_old'],
    'circle-stop': [V + 'stop_circle', V + 'stop_circle_old', M + 'stop_circle'],
    'frown': [C + 'sad_tab', C + 'crashed_tab_old'],
    'paperclip': [C + 'attach_file', C + 'attach_file_old'],
    'image-plus': [C + 'add_photo_alternate', C + 'add_photo_alternate_old'],
    'wallet': [C + 'wallet'],
}

# One patch per icon directory, in this order (patches/series).
GROUPS = [
    ('0001-lucide-components-vector-icons', [V],
     'components/vector_icons (toolbar, permissions, tab alerts, common)'),
    ('0002-lucide-chrome-vector-icons', [C],
     'chrome/app/vector_icons (toolbar, page actions, menus)'),
    ('0003-lucide-omnibox-vector-icons', [O],
     'components/omnibox/browser/vector_icons (address bar and suggestions)'),
    ('0004-lucide-views-media-vector-icons', [U, M],
     'ui/views/vector_icons and components/media_message_center/vector_icons\n'
     '(dialogs, menus, media controls)'),
]


# WebUI iconsets (cr-iconset <g id="...">): id -> Lucide name, per file. The
# <g> gets Lucide's content, viewBox 0 0 24 24 (cr-iconset copies a <g>'s
# viewBox to the <svg>) and stroke attributes, in both the rounded and the
# old branch of each file.
WEBUI_CR = {
    'add': 'plus', 'arrow-back': 'arrow-left', 'arrow-drop-up': 'chevron-up',
    'arrow-drop-down': 'chevron-down', 'arrow-forward': 'arrow-right',
    'arrow-right': 'chevron-right', 'cancel': 'circle-x',
    'cancel-filled': 'circle-x', 'check': 'check',
    'check-circle': 'circle-check', 'chevron-left': 'chevron-left',
    'chevron-right': 'chevron-right', 'chrome-product': 'circle-dot',
    'close': 'x', 'cloud-off': 'cloud-off', 'computer': 'monitor',
    'delete': 'trash-2', 'devices': 'monitor-smartphone',
    'domain': 'building-2', 'download': 'download', 'edit': 'pencil',
    'edit-filled': 'pencil', 'error': 'circle-alert',
    'error-filled': 'circle-alert', 'expand-less': 'chevron-up',
    'expand-more': 'chevron-down', 'extension': 'puzzle',
    'chrome-extension-filled': 'puzzle', 'file-download': 'download',
    'fullscreen': 'maximize', 'group': 'users', 'group-filled': 'users',
    'help': 'circle-help', 'history': 'history', 'info': 'info',
    'info-filled': 'info', 'info-outline': 'info',
    'keyboard-arrow-down': 'chevron-down', 'keyboard-arrow-up': 'chevron-up',
    'location-on': 'map-pin', 'location-on-filled': 'map-pin',
    'menu': 'menu', 'mic': 'mic', 'mic-filled': 'mic',
    'more-vert': 'ellipsis-vertical', 'open-in-new': 'external-link',
    'password-manager': 'key-round', 'person': 'user-round',
    'person-filled': 'user-round', 'print': 'printer',
    'print-filled': 'printer', 'schedule': 'clock', 'search': 'search',
    'security': 'shield', 'settings': 'settings',
    'settings-filled': 'settings', 'star': 'star', 'star-filled': 'star',
    'sync': 'refresh-cw', 'thumb-down': 'thumbs-down',
    'thumb-down-filled': 'thumbs-down', 'thumb-up': 'thumbs-up',
    'thumb-up-filled': 'thumbs-up', 'videocam': 'video',
    'warning': 'triangle-alert', 'warning-filled': 'triangle-alert',
    'draft-filled': 'file',
}
WEBUI_SETTINGS = {
    'accessibility': 'accessibility', 'account-box': 'circle-user-round',
    'account-circle': 'circle-user-round',
    'account-circle-filled': 'circle-user-round', 'apps': 'layout-grid',
    'archive': 'archive', 'bar-chart': 'chart-column', 'block': 'ban',
    'bluetooth': 'bluetooth', 'bluetooth-disabled': 'bluetooth-off',
    'bluetooth-searching': 'bluetooth-searching', 'broken-image': 'image-off',
    'build': 'wrench', 'checklist': 'list-checks',
    'chrome-extension': 'puzzle', 'chrome-product': 'circle-dot',
    'cloud-filled': 'cloud', 'credit-card': 'credit-card',
    'dashboard': 'layout-dashboard', 'delete': 'trash-2',
    'desktop-windows': 'monitor', 'devices': 'monitor-smartphone',
    'directions-car': 'car', 'dns': 'server', 'download': 'download',
    'edit-square': 'square-pen', 'fact-check': 'list-checks',
    'feedback': 'message-square-warning', 'filter-list': 'list-filter',
    'front-hand': 'hand', 'gavel': 'gavel', 'globe': 'globe',
    'gshield': 'shield-check', 'history': 'history', 'home': 'house',
    'hourglass': 'hourglass', 'iban-custom': 'landmark', 'id-card': 'id-card',
    'incognito': 'hat-glasses', 'install-desktop': 'monitor-down',
    'install-desktop-off-custom': 'monitor-x', 'interests': 'shapes',
    'keyboard-lock': 'keyboard', 'language': 'languages',
    'lightbulb': 'lightbulb', 'lightbulb-2': 'lightbulb',
    'lightbulb-tips': 'lightbulb', 'link': 'link', 'local-shipping': 'truck',
    'location-on': 'map-pin', 'mail-filled': 'mail',
    'notification-add': 'bell-plus', 'palette': 'palette',
    'passkey': 'fingerprint', 'passport': 'book',
    'password-manager': 'key-round', 'person': 'user-round',
    'picture-in-picture': 'picture-in-picture-2',
    'power-settings-new': 'power', 'print': 'printer', 'refresh': 'rotate-cw',
    'restart-alt': 'rotate-ccw', 'router': 'router', 'search': 'search',
    'security': 'shield', 'shield': 'shield', 'shopping-bag': 'shopping-bag',
    'smartphone': 'smartphone', 'speed': 'gauge', 'summarize': 'file-text',
    'sync-disabled': 'refresh-cw-off', 'tablet': 'tablet',
    'text-select-cursor': 'text-cursor', 'timer': 'timer',
    'touchpad-mouse': 'mouse', 'translate': 'languages', 'travel': 'plane',
    'undo': 'undo-2', 'wallet': 'wallet', 'warning': 'triangle-alert',
    'web': 'globe', 'web-asset': 'app-window', 'work': 'briefcase',
}
WEBUI_FILES = [
    ('ui/webui/resources/cr_elements/icons.html.ts', WEBUI_CR),
    ('chrome/browser/resources/settings/icons.html.ts', WEBUI_SETTINGS),
]
WEBUI_PATCH = '0009-lucide-webui-icons'

_G = re.compile(r'<g id="([a-z0-9-]+)"[^>]*>.*?</g>', re.S)


def lucide_inner(svg_text):
    """Lucide SVG children as markup (no xmlns, attributes as in the file)."""
    body = re.sub(r'<!--.*?-->', '', svg_text, flags=re.S)
    body = re.search(r'<svg[^>]*>(.*)</svg>', body, re.S).group(1)
    return ''.join(line.strip() for line in body.splitlines())


def webui_replace(text, mapping, lucide_dir, used):
    def sub(m):
        name = mapping.get(m.group(1))
        if not name:
            return m.group(0)
        used.add(name)
        return ('<g id="%s" viewBox="0 0 24 24" fill="none" '
                'stroke="currentColor" stroke-width="1.5" '
                'stroke-linecap="round" stroke-linejoin="round">%s</g>' % (
                    m.group(1),
                    lucide_inner((lucide_dir / (name + '.svg')).read_text())))
    return _G.sub(sub, text)


def build_webui(lucide_dir, cache, out_dir, version):
    chunks = []
    used = set()
    for path, mapping in WEBUI_FILES:
        old = upstream(path, cache, version)
        new = webui_replace(old, mapping, lucide_dir, used)
        chunks.append(''.join(difflib.unified_diff(
            old.splitlines(True), new.splitlines(True),
            'a/' + path, 'b/' + path)))
    header = (
        'Orbverse icons: Lucide in the WebUI iconsets (cr:, cr20:, settings:,\n'
        'settings20:).\n\n'
        'Owner rule (docs/DESIGN.md "Icons"): only Lucide icons. Each mapped\n'
        '<g id> of ui/webui/resources/cr_elements/icons.html.ts and\n'
        'chrome/browser/resources/settings/icons.html.ts (both the rounded and\n'
        'the old branch) now holds the Lucide drawing (lucide-static %s, ISC)\n'
        'with viewBox 0 0 24 24 (cr-iconset copies it to the <svg>), no fill\n'
        'and a 1.5 currentColor stroke with round caps and joins, so every\n'
        '<cr-icon icon="cr:..."> on Orbverse pages (Settings side list and\n'
        'rows, toolbars, common buttons) draws Lucide. Ids not mapped keep\n'
        "Chromium's drawing. Generated by scripts/lucide_icons.py; do not\n"
        'edit by hand. Lucide icons used: %s.\n\n' % (
            LUCIDE_VERSION, ', '.join(sorted(used))))
    (out_dir / (WEBUI_PATCH + '.patch')).write_text(header + ''.join(chunks))
    print('wrote', WEBUI_PATCH)


def num(v):
    v = round(float(v), 3)
    if v == int(v):
        return str(int(v))
    return ('%.3f' % v).rstrip('0').rstrip('.') + 'f'


TOK = re.compile(r'[MmLlHhVvCcSsQqTtAaZz]|[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?')


def parse_path(d):
    """SVG path data -> absolute .icon commands (Lucide 24 px coordinates)."""
    toks = TOK.findall(d)
    cmds = []
    i = 0
    cmd = None
    cx = cy = sx = sy = 0.0
    last_c2 = last_q = None

    def nxt():
        nonlocal i
        v = float(toks[i])
        i += 1
        return v

    def flag():
        nonlocal i
        t = toks[i]
        if len(t) > 1 and t[0] in '01' and not t.startswith(('0.', '1.')):
            toks[i] = t[1:]
            return float(t[0])
        i += 1
        return float(t)

    while i < len(toks):
        t = toks[i]
        if t.isalpha():
            cmd = t
            i += 1
            if cmd in 'Zz':
                cmds.append(['CLOSE'])
                cx, cy = sx, sy
                last_c2 = last_q = None
                continue
        rel = cmd.islower()
        c = cmd.upper()
        ox, oy = (cx, cy) if rel else (0.0, 0.0)
        if c == 'M':
            x, y = nxt() + ox, nxt() + oy
            cmds.append(['MOVE_TO', x, y])
            cx, cy = sx, sy = x, y
            cmd = 'l' if rel else 'L'
            last_c2 = last_q = None
        elif c == 'L':
            x, y = nxt() + ox, nxt() + oy
            cmds.append(['LINE_TO', x, y])
            cx, cy = x, y
            last_c2 = last_q = None
        elif c == 'H':
            cx = nxt() + ox
            cmds.append(['LINE_TO', cx, cy])
            last_c2 = last_q = None
        elif c == 'V':
            cy = nxt() + oy
            cmds.append(['LINE_TO', cx, cy])
            last_c2 = last_q = None
        elif c == 'C':
            x1, y1, x2, y2 = nxt() + ox, nxt() + oy, nxt() + ox, nxt() + oy
            x, y = nxt() + ox, nxt() + oy
            cmds.append(['CUBIC_TO', x1, y1, x2, y2, x, y])
            cx, cy = x, y
            last_c2, last_q = (x2, y2), None
        elif c == 'S':
            x2, y2, x, y = nxt() + ox, nxt() + oy, nxt() + ox, nxt() + oy
            x1, y1 = ((2 * cx - last_c2[0], 2 * cy - last_c2[1])
                      if last_c2 else (cx, cy))
            cmds.append(['CUBIC_TO', x1, y1, x2, y2, x, y])
            cx, cy = x, y
            last_c2, last_q = (x2, y2), None
        elif c == 'Q':
            x1, y1, x, y = nxt() + ox, nxt() + oy, nxt() + ox, nxt() + oy
            cmds.append(['QUADRATIC_TO', x1, y1, x, y])
            cx, cy = x, y
            last_q, last_c2 = (x1, y1), None
        elif c == 'T':
            x, y = nxt() + ox, nxt() + oy
            x1, y1 = ((2 * cx - last_q[0], 2 * cy - last_q[1])
                      if last_q else (cx, cy))
            cmds.append(['QUADRATIC_TO', x1, y1, x, y])
            cx, cy = x, y
            last_q, last_c2 = (x1, y1), None
        elif c == 'A':
            rx, ry, rot = nxt(), nxt(), nxt()
            large, sweep = flag(), flag()
            x, y = nxt() + ox, nxt() + oy
            cmds.append(['ARC_TO', rx, ry, rot, large, sweep, x, y])
            cx, cy = x, y
            last_c2 = last_q = None
        else:
            raise ValueError('path command ' + cmd)
    return cmds


def element_cmds(el):
    tag = el.tag.split('}')[-1]
    a = el.attrib

    def f(k, d=None):
        return float(a.get(k, d))

    if tag == 'path':
        return parse_path(a['d'])
    if tag == 'circle':
        return [['CIRCLE', f('cx'), f('cy'), f('r')]]
    if tag == 'ellipse':
        return [['OVAL', f('cx'), f('cy'), f('rx'), f('ry')]]
    if tag == 'line':
        return [['MOVE_TO', f('x1'), f('y1')], ['LINE_TO', f('x2'), f('y2')]]
    if tag in ('polyline', 'polygon'):
        pts = [float(v) for v in re.findall(r'[-+]?(?:\d+\.?\d*|\.\d+)', a['points'])]
        out = [['MOVE_TO', pts[0], pts[1]]]
        out += [['LINE_TO', pts[k], pts[k + 1]] for k in range(2, len(pts), 2)]
        if tag == 'polygon':
            out.append(['CLOSE'])
        return out
    if tag == 'rect':
        x, y, w, h = f('x', 0), f('y', 0), f('width'), f('height')
        rx = float(a.get('rx', a.get('ry', 0)))
        if rx:
            return [['ROUND_RECT', x, y, w, h, rx]]
        return [['MOVE_TO', x, y], ['LINE_TO', x + w, y], ['LINE_TO', x + w, y + h],
                ['LINE_TO', x, y + h], ['CLOSE']]
    raise ValueError('svg element ' + tag)


# Arguments that are not coordinates or lengths (ARC_TO rotation and flags).
_UNSCALED = {'ARC_TO': {2, 3, 4}}


def scale_cmd(cmd, s):
    name, args = cmd[0], cmd[1:]
    keep = _UNSCALED.get(name, set())
    return [name] + [v if k in keep else v * s for k, v in enumerate(args)]


def svg_elements(svg_text):
    root = ET.fromstring(re.sub(r'<!--.*?-->', '', svg_text, flags=re.S))
    return list(root)


def default_canvas(icon_text):
    """Smallest CANVAS_DIMENSIONS of an .icon file (its default size)."""
    sizes = [int(m) for m in re.findall(r'^\s*CANVAS_DIMENSIONS,\s*(\d+)',
                                        icon_text, flags=re.M)]
    return min(sizes) if sizes else 48


def has_flips(icon_text):
    return re.search(r'^\s*FLIPS_IN_RTL\s*,', icon_text, flags=re.M) is not None


def _emit(lines, cmds, s):
    for c in cmds:
        c = scale_cmd(c, s)
        lines.append(', '.join([c[0]] + [num(v) for v in c[1:]]) + ',')


def convert(svg_text, lucide_name, canvas, flips=False, fill=False):
    s = canvas / 24.0
    lines = [
        '// Copyright 2026 The Orbverse Project. All rights reserved.',
        '// Use of this source code is governed by a BSD-style license that can be',
        '// found in the LICENSE file.',
        '//',
        '// ORBVERSE: Lucide "%s"%s (lucide-static %s, ISC licence:' % (
            lucide_name, ', filled' if fill else '', LUCIDE_VERSION),
        "// third_party/orbverse_lucide/LICENSE) in place of Chromium's icon",
        "// (scripts/lucide_icons.py). Lucide's 24 px grid scaled to this icon's",
        '// %d px canvas: stroke 1.5 at 24, round caps and joins.' % canvas,
        '',
        'CANVAS_DIMENSIONS, %d,' % canvas,
    ]
    if flips:
        lines.append('FLIPS_IN_RTL,')
    elements = [element_cmds(el) for el in svg_elements(svg_text)]
    first = True
    if fill:
        for cmds in elements:
            if not first:
                lines.append('NEW_PATH,')
            first = False
            _emit(lines, cmds, s)
    for cmds in elements:
        if not first:
            lines.append('NEW_PATH,')
        first = False
        lines.append('STROKE, %s,' % num(STROKE * s))
        _emit(lines, cmds, s)
    return '\n'.join(lines) + '\n'


def chromium_version():
    return (ROOT / 'ungoogled-chromium' / 'chromium_version.txt').read_text().strip()


def upstream(path, cache, version):
    dest = cache / version / path
    if not dest.exists():
        dest.parent.mkdir(parents=True, exist_ok=True)
        url = RAW.format(version=version, path=path)
        with urllib.request.urlopen(url, timeout=60) as resp:
            dest.write_bytes(resp.read())
    return dest.read_text()


def entries():
    """Sorted (upstream .icon path, lucide name, fill)."""
    seen = {}
    for name, paths in MAPPING.items():
        fill = name.endswith('*')
        for p in paths:
            path = p + '.icon'
            if path in seen:
                raise SystemExit('mapped twice: ' + path)
            seen[path] = (name.rstrip('*'), fill)
    return sorted((p, n, f) for p, (n, f) in seen.items())


def in_dir(path, prefix):
    return path.startswith(prefix) and '/' not in path[len(prefix):]


def build(lucide_dir, cache, out_dir, version):
    out_dir.mkdir(parents=True, exist_ok=True)
    all_entries = entries()
    for stem, prefixes, what in GROUPS:
        chunks = []
        names = set()
        for path, name, fill in all_entries:
            if not any(in_dir(path, p) for p in prefixes):
                continue
            old = upstream(path, cache, version)
            new = convert((lucide_dir / (name + '.svg')).read_text(), name,
                          default_canvas(old), has_flips(old), fill)
            names.add(name)
            chunks.append(''.join(
                line if line.endswith('\n')
                else line + '\n\\ No newline at end of file\n'
                for line in difflib.unified_diff(
                    old.splitlines(True), new.splitlines(True),
                    'a/' + path, 'b/' + path)))
        header = (
            "Orbverse icons: Lucide in place of Chromium's vector icons in\n"
            '%s.\n\n'
            'Owner rule: the browser UI uses only Lucide icons (docs/DESIGN.md\n'
            '"Icons"). Each listed upstream .icon file now holds the Lucide\n'
            'drawing (lucide-static %s, ISC, //third_party/orbverse_lucide),\n'
            'so every caller of the icon draws Lucide without code changes.\n'
            "The 24 px Lucide grid is scaled to the icon's own default canvas\n"
            '(stroke 1.5 at 24), so callers that use the default size keep\n'
            'their layout. Generated by scripts/lucide_icons.py; do not edit\n'
            'by hand. Lucide icons used: %s.\n\n' % (
                what, LUCIDE_VERSION, ', '.join(sorted(names))))
        (out_dir / (stem + '.patch')).write_text(header + ''.join(chunks))
        print('wrote', stem, len(chunks), 'icons')


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--lucide', type=Path, required=True,
                        help="lucide-static's icons/ directory")
    parser.add_argument('--cache', type=Path,
                        default=Path('/tmp/orbverse-icon-cache'),
                        help='cache of upstream .icon files')
    parser.add_argument('--out', type=Path,
                        default=ROOT / 'patches' / 'orbverse' / 'icons')
    args = parser.parse_args()
    build(args.lucide, args.cache, args.out, chromium_version())
    build_webui(args.lucide, args.cache, args.out, chromium_version())


if __name__ == '__main__':
    main()
