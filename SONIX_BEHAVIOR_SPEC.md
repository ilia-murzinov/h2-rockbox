# HIFI WALKER H2 port

## Goal

Port the Sonix Player interface and its library/playback behavior to the HIFI
WALKER H2. The R1 executable and firmware image cannot run on H2: this app is a
Linux process linked to LVGL and R1 services, while H2 boots native Rockbox on
the Eros Q target.

## Hardware and base

- H2 is an Eros Q native / Ingenic X1000 target with a 320×240 LCD, scroll wheel,
  physical keys, and ESS ES9018K2M DAC.
- Rockbox target name is `erosqnative`.
- Start from `dismal-ad/h2-rockbox`, which already targets H2 and includes a
  code-drawn custom UI, cover flow, and Bluetooth audio. It is a much closer
  hardware base than the R1 Linux firmware.
- H2 hardware and firmware revisions matter. Confirm the player’s revision and
  bootloader compatibility before making any install image. Bluetooth support
  in the cited fork is documented for hardware revision 4.

## Port boundary

Keep reusable application logic where practical. Replace the platform layer;
do not try to link the current `main.c` or Linux device modules into Rockbox.

| Sonix Player area | H2 implementation |
| --- | --- |
| LVGL shell, menus, library pages, now playing | Recreate in Rockbox LCD/UI code, matching 320×240 and H2 wheel/button navigation |
| SQLite library, metadata, playlists, queue and resume | Adapt storage to Rockbox filesystem and settings APIs; preserve data behavior and schemas where possible |
| Audio decode and playback | Use Rockbox codec/audio pipeline; port only missing format or DSP behavior |
| ALSA, evdev, framebuffer, backlight, power, USB, ADB, Linux threads/processes | Replace with Rockbox target APIs; omit unsupported services or map them to H2 equivalents |
| Bluetooth source/receiver | Use H2 fork support and reconcile its controls/settings with Sonix behavior |
| Fonts, icons, artwork and translations | Reuse assets where license and memory allow; redraw or resize for 320×240 |

## Behavior parity specification

This describes the current Sonix Player behavior the H2 port should match.
Keep the same user-visible behavior where H2 hardware allows it. Map touch
gestures to wheel and buttons when the H2 has no touch input.

### Global shell and navigation

- Start on a monochrome, text-led 2×3 home grid: **NOW PLAYING**, **SETTINGS**,
  **ARTISTS**, **GENRES**, **COMPOSERS**, **PERFORMERS**.
- The status bar shows volume, wired headphone state, whether a track is loaded,
  short-lived library scan state, Bluetooth state when hardware exists, battery,
  and a home action. Home returns to the grid.
- Back unwinds the current browse level. On the R1, a left-edge swipe performs
  Back and sideways sleeve drag opens lyrics. H2 must map these to physical
  controls or wheel actions.
- Preserve the current theme and accent settings where practical. The current
  UI has dark/light palettes, six accent presets (blue default, orange, yellow,
  green, purple, pink), optional dynamic tint, rounded corners, and status-bar
  visibility controls. Device-specific settings that cannot map to H2 hardware
  should not be shown.

### Home and regular library

- **NOW PLAYING** opens the player sheet. It shows cover art, track metadata,
  format/quality, progress, queue position, transport, favourite, repeat/shuffle,
  and a menu for queue, album, and details. Lyrics open from the sleeve gesture.
- **ARTISTS** browses artist → album → tracks. **GENRES** browses genre → artist
  → album → tracks. Tapping a track starts playback at that track and keeps the
  remaining list as the queue.
- Library name lists support A–Z/Z–A ordering. Track and album lists add sort
  options where available, including date-added and year. Album track lists
  group multi-disc tracks under disc headings. Rows show artwork/quality and
  mark the currently playing track.
- Row selection supports adding selected tracks to the queue and adding or
  removing favourites. Track menus expose details and related actions.
- Favourites, playlists, most-played, search, folder browsing, queue editing,
  and playback history are part of the existing regular library behavior and
  must be retained in the port.

### Classical library

- **COMPOSERS** uses tracks whose genre is `Classical`. Browse composer → work →
  recording → tracks. Composer comes from `TCOM`; work comes from
  `TXXX:WORK`. Track rows retain recording order and play through the selected
  recording queue.
- Tracks with no work tag appear under **Collections and recitals** in the
  classical data model. Matching concerto/sonata labels use one composer-and-
  opus work name across recordings.
- **PERFORMERS** splits `TXXX:PERFORMER` values on semicolons and browses
  performer → composer → work → recording → tracks. Rescan after changing tags.
- Rockbox's current tag database has no indexed Performer field. The initial H2
  home shortcut temporarily opens Album Artists; this is not parity and must be
  replaced by performer metadata indexing before calling the port complete.
- Both entry pages have a play-all action for the current level. Empty result
  shows a rescan prompt.

### Scan and card state

- With an empty library, opening a library tile opens the first-scan folder
  picker. The **SETTINGS** page also has a library scan action for rescans.
- The picker lists top-level card folders. Choose folders, then start the scan.
  The scan screen reports progress/count and supports cancel; completed scan
  returns to home. Scan state appears in the status bar.
- No card blocks library access with a notice. On R1, USB mass-storage ownership
  also blocks library access. H2 behavior should follow its Rockbox storage
  ownership rules.
- Detect-changes is enabled after the first scan unless the user has already
  chosen that setting. Card return checks for library changes.

### Settings

- **SETTINGS** opens one scrollable page. It contains library rescan, brightness,
  Bluetooth controls and paired devices, plus an ADB toggle pinned at the
  bottom on R1. H2 has no ADB service, so omit that row and use Rockbox USB
  behavior instead.
- Brightness changes live while moving the slider and saves on release. Use
  H2 backlight support and its valid range.
- Bluetooth switch powers the radio. Turning it on tries the last device.
  Paired rows connect on tap; connected rows open disconnect/forget/rename
  actions. Search scans and tapping a discovered device pairs it. Receiver mode
  is available only when supported and requires disconnecting headphones first.
  Bluetooth audio settings include local name, absolute-volume sync, and codec
  options when supported by the H2 build.
- A long-press on the Bluetooth status icon reconnects the last headphones.
  Show connecting/cancel, success, failure, and no-recent-device feedback.
- Settings persistence must survive reboot. Store player options through the
  Rockbox settings/config system rather than Linux config paths.

### Playback persistence and power

- Save current track, position, queue, and queue position. After reboot, restore
  the last track paused at its previous position and restore the queue.
- Repeat cycles normal → repeat all → repeat one → shuffle → shuffle+repeat →
  normal. Next/previous, seek, volume, pause/resume, and queue actions must keep
  their current semantics.
- R1 power menu offers shutdown/restart and screen-off controls. H2 must use
  Rockbox power and lock APIs and preserve equivalent actions where exposed.

## Work sequence

1. Build and run the existing H2 fork unchanged. Record source revision, target
   config, available RAM, build output, and H2 hardware/firmware revision.
2. Inventory Sonix features and classify each as reusable logic, UI port, H2
   native feature, or unsupported. Match the current key/wheel behavior and
   screen layouts before adding library features.
3. Port the UI shell and playback screen. Keep the existing Rockbox audio path
   and input stack working throughout.
4. Port library scan, metadata, browse categories, search, playlists, queue,
   favorites, resume, and settings in small slices. Keep behavior parity as the
   acceptance target; document any hardware-only differences.
5. Add artwork and the remaining supported audio behaviors. Measure memory and
   render speed on device; the R1 feature set is too large to assume it fits.
6. Build an SD-card Rockbox package, test on the actual H2 revision, and retain
   a documented recovery path to stock firmware.

## Current blocker

No Rockbox checkout or H2 device dump is present in this workspace. The current
network sandbox also failed to resolve GitHub during a read-only remote check.
The next concrete step is to obtain the H2 Rockbox source tree locally (or
restore network access) and record the target device’s hardware and firmware
revision. Do not package or flash the R1 firmware for H2.
