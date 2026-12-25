# Using Konveyor with Nix

The flake at `github:DevL0rd/Konveyor` provides a package, a NixOS module, a Home Manager module and an overlay for `x86_64-linux` and `aarch64-linux`. It needs a git revision (a git checkout or a locked flake input) because the KWin plugin ids are named after it.

## Install

```nix
{
  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/nixos-unstable";
    home-manager = {
      url = "github:nix-community/home-manager";
      inputs.nixpkgs.follows = "nixpkgs";
    };
    konveyor = {
      url = "github:DevL0rd/Konveyor";
      inputs.nixpkgs.follows = "nixpkgs";
      inputs.home-manager.follows = "home-manager";
    };
  };

  outputs = { nixpkgs, home-manager, konveyor, ... }: {
    nixosConfigurations.myhost = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        konveyor.nixosModules.default
        home-manager.nixosModules.home-manager
        {
          programs.konveyor.enable = true;
          home-manager.users.me.imports = [ konveyor.homeModules.default ];
        }
      ];
    };
  };
}
```

The Home Manager module follows `programs.konveyor.enableWidgets` of the NixOS module. It also uses `programs.konveyor.settings` from the NixOS module as its default when Home Manager runs as a NixOS module, so you can declare host-wide settings in one place. For the package alone, use `konveyor.packages.<system>.konveyor` or `konveyor.overlays.default`.

## Declarative settings

Both modules expose `programs.konveyor.settings`. It covers the Konveyor config: globals, input, layout, gestures, animations, overview, overview effects, minimap, zoom, named border styles, monitor profiles, outputs, workspaces, window rules, binds and taskbar settings.

```nix
{
  programs.konveyor = {
    enable = true;

    settings = {
      # Global flags
      hideDesktopWidgets = false;
      disableMinimize = false;
      audioBeatThreshold = 2.5;

      # Layout
      layout = {
        gaps = 8;
        centerFocusedColumn = "on-overflow";
        defaultColumnWidth = { proportion = 0.45; };
        presetColumnWidths = [ { proportion = 0.3; } { fixed = 960; } ];
        struts = { left = 0; right = 0; top = 0; bottom = 0; };
        focusRing = {
          on = true;
          width = 2;
          activeColor = "accent";
          inactiveStyle = "Subtle";
        };
        tabIndicator = {
          on = true;
          position = "left";
          activeColor = "#88c0d0";
          activeGradient = { from = "#88c0d0"; to = "#5e81ac"; angle = 90; };
          length.totalProportion = 0.6;
        };
        insertHint = {
          on = true;
          gradient = { from = "#ffffff"; to = "#88c0d0"; };
        };
        eventEffects = [
          { event = "focus"; style = "Nix-Glow"; reach = "self"; mode = "once"; duration = 0.6; }
        ];
      };

      # Input and gestures
      input = {
        modKey = "Super";
        warpMouseToFocus = true;
        warpMouseMode = "center-xy";
      };
      gestures = {
        hotCorners = { enabled = false; };
        touchpad = { enabled = true; naturalSwipe = true; swipeFingers = 3; };
      };

      # Animations
      animations = {
        enabled = true;
        slowdown = 1.0;
        windowOpen = { kind = "spring"; dampingRatio = 0.8; stiffness = 900; epsilon = 0.0001; };
        windowResize = { kind = "easing"; durationMs = 200; curve = "cubic-bezier"; bezier = [ 0.2 0.8 0.2 1 ]; };
      };

      # Declarative collections (these replace the old values)
      borderStyles."Nix-Glow".layers = [
        {
          kind = "gradient";
          colors = [ "#88c0d0" "#5e81ac" ];
          angle = 90;
          speed = 0.8;
          drives = [ { setting = "width"; signal = "audio.bass"; amount = 4; smooth = 0.1; } ];
        }
        { kind = "glow"; colors = [ "accent" ]; width = 4; }
      ];
      windowRules = [
        {
          match = [ { appId = "firefox"; } ];
          openFloating = true;
          floatChildWindows = true;
          focusRing = { on = false; };
          defaultFloatingPosition = { x = 20; y = 20; relativeTo = "top-right"; };
          geometryCornerRadius = { topLeft = 4; topRight = 4; bottomRight = 0; bottomLeft = 0; };
        }
      ];
      binds = [
        {
          trigger = "Mod+Return";
          repeat = false;
          action = { name = "focus-column-right"; };
        }
      ];

      monitorProfiles."Ultrawide".match = { name = "DP-1"; aspectRatioAbove = 2.0; };
      monitorProfiles."Ultrawide".layout.gaps = 12;
      outputs."HDMI-A-1".layout.presetColumnWidths = [ { proportion = 0.5; } ];
      outputs."HDMI-A-1".hotCorners = { enabled = false; topLeft = true; };
      workspaces."Code".openOnOutput = "DP-1";

      # taskbarrc keys; keys not listed here are left untouched
      taskbar = {
        iconSize = 48;
        showApps = false;
        launchers = [ "org.kde.konsole.desktop" ];
      };
    };
  };
}
```

### Ownership and update behavior

* Every leaf defaults to `null`, which means “Nix does not manage this setting”. Unset leaves stay under Konveyor UI control.
* Explicit values are re-asserted on every switch, including `false`, `0`, `""` and `[]`. An empty list is a real value: it empties a declarative collection.
* `settings` is applied by `konveyor config set --operations …` in a Home Manager activation hook after `konveyorSeedConfigs`. It writes through the app's own config writer, so the KCM, Kontrol Panel and the running KWin effect see the change through their existing file watchers. The D-Bus method `SetConfig` is used when a command is sent to a running instance; the activation hook writes files directly so it does not depend on a desktop session being up.
* `configKdl` only provides the seed `config.kdl`. With `manageConfig = false` (default) the seed is written once; settings are then layered on top on every switch. With `manageConfig = true` the whole file is Nix-owned.
* `manageConfig = true` combined with any non-null `settings` is rejected with a clear error. Choose either whole-file ownership or per-leaf ownership.
* `taskbar` maps to `konveyor/taskbarrc`; only keys present in the attrset are written, so other taskbar settings remain user-owned.
* Declarative collections replace the previous collection, matched by node identity:
  * `borderStyles`, `monitorProfiles`, `outputs`, `workspaces` — keyed by their name.
  * `windowRules` — positional, in the order given.
  * `binds` — replaces all children of the `binds` block, keyed by trigger.
  * `layout.eventEffects` — replaces the `on` children of `layout`.
* Values with special KDL shapes are encoded automatically: sizes become `proportion`/`fixed` children, gradients become property leaves, floating positions and tab-indicator lengths become property leaves, and corner radii become one or four arguments.

## NixOS options (`programs.konveyor`)

| Option | Default | Purpose |
| --- | --- | --- |
| `enable` | `false` | Install the package and set the plugin and QML paths. |
| `package` | flake package | Use a custom build. |
| `enableWidgets` | `true` | Enable the Home Manager widgets for users on this host. |
| `managePlasma` | `false` | Enable Plasma 6 from this module. |
| `settings` | `{ }` | Declarative settings shared with Home Manager; see below. |

## Home Manager options (`programs.konveyor`)

| Option | Default | Purpose |
| --- | --- | --- |
| `enable` | `osConfig.programs.konveyor.enableWidgets` or `false` | Enable widgets, services and desktop entries. |
| `package` | flake package | Use a custom build. |
| `kontrolPanelOnly` | `false` | Install only the Kontrol Panel, like `widgets/install.sh --kontrol-panel-only`. |
| `hideDesktopWidgets` | `true` | Replace Plasma's desktop containment with the patched one that hides desktop widgets under windows. |
| `configKdl` | `null` | Custom `config.kdl` source. |
| `manageConfig` | `false` | Nix owns `config.kdl`; otherwise it is seeded once and left to the Konveyor UI. Conflicts with `settings`. |
| `settings` | NixOS `settings` or `{ }` | Declarative per-user settings; applied on activation. |
| `manageKwinPlugin` | `true` | Enable the versioned KWin plugins in `kwinrc`. |
| `manageShortcuts` | `false` | Own the Kontrol Panel and Games shortcuts. |
| `enableServices` | `true` | Install the `konveyor-widgets` and `konveyor-kontrol-panel` user services. |
| `enableSycoca` | `true` | Refresh the KDE desktop-file cache on activation. |
| `extraPackages` | `[ ]` | Extra packages for the user environment. |

## Settings reference

All leaves are `null` unless set. In the tables, `enum: a | b` means a string restricted to those values, and “number” accepts integers as well.

### Top level

| Option | Type | Meaning |
| --- | --- | --- |
| `hideDesktopWidgets` | bool | Hide desktop widgets under windows. |
| `fillPanelsOnMaximize` | bool | Stretch panels while a window is maximized to edges. |
| `disableMinimize` | bool | Do not minimize windows. |
| `audioBeatThreshold` | number | Audio beat threshold (1–4). |
| `configNotificationDisableFailed` | bool | Suppress config-load failure notifications. |
| `experiments.preventFullscreenMinimize` | bool | Do not minimize fullscreen windows. |
| `experiments.preventFullscreenExit` | bool | Do not exit fullscreen unexpectedly. |
| `experiments.peekDesktop.on` | bool | Enable peek-desktop. |
| `experiments.peekDesktop.delayMs` | int | Delay before other windows fade. |

### `input`

| Option | Type | Meaning |
| --- | --- | --- |
| `focusFollowsMouse` | bool | Focus the window under the pointer. |
| `warpMouseToFocus` | bool | Move the pointer to the focused window. |
| `warpMouseMode` | enum: separate \| center-xy \| center-xy-always | Warp target. `separate` leaves off the `mode` property. |
| `workspaceAutoBackAndForth` | bool | Return to the previous workspace automatically. |
| `focusKeysFollowMouse` | bool | Direct focus keys to the window under the pointer. |
| `modKey` | str | Konveyor modifier, e.g. `Super`. |

### `layout`

| Option | Type | Meaning |
| --- | --- | --- |
| `fixedWorkspaceCount` | int | Fixed workspaces per monitor; `0` means dynamic. |
| `horizontalDesktops` | bool | Lay out KDE desktops horizontally. |
| `wrapWorkspaces` / `wrapColumns` | bool | Wrap at workspace/column ends. |
| `gaps` | number | Gap between windows. |
| `centerFocusedColumn` | enum: never \| always \| on-overflow | Center the focused column. |
| `newColumnPosition` | enum: left \| right | Where new columns open. |
| `alwaysExpandSingleColumn` / `alwaysCenterSingleColumn` | bool | Stretch or center a lone column. |
| `emptyWorkspaceAboveFirst` | bool | Keep an empty workspace above the first. |
| `defaultColumnDisplay` | enum: normal \| tabbed | Default column display. |
| `presetColumnWidths` | list of size | Preset column widths. |
| `presetWindowHeights` | list of size | Preset window heights. |
| `defaultColumnWidth` | size | Default width; `{ }` leaves it unset. |
| `rememberWindowSizes` / `rememberWindowPositions` | bool | Remember per-window geometry. |
| `restoreWindowsAtLogin` | bool | Put the windows that reopen at login back where they were at logout. |
| `groupAppWindows` | enum: off \| beside \| stack | Group windows of the same app. |
| `maxRowsPerColumn` | int | Maximum rows per column. |
| `newWindowPlacement` | enum: column \| stack | Where new windows open. |
| `floatChildWindows` | bool | Float later windows of an app. |
| `backgroundColor` | str | Layout background color. |

Shared layout sub-blocks (also available under `monitorProfiles.<name>.layout`, `outputs.<name>.layout` and `workspaces.<name>.layout`):

| Block | Leaves |
| --- | --- |
| `struts` | `left`, `right`, `top`, `bottom` (number) — screen edge gaps. |
| `focusRing`, `border` | border rule: `on` (bool), `width` (number), `activeColor`, `inactiveColor`, `urgentColor` (str or `accent`), `activeGradient`, `inactiveGradient`, `urgentGradient` (gradient), `activeStyle`, `inactiveStyle`, `urgentStyle` (str). |
| `tabIndicator` | `on`, `hideWhenSingleTab`, `placeWithinColumn` (bool); `activeColor`, `inactiveColor`, `urgentColor` (str or `accent`); `activeGradient`, `inactiveGradient`, `urgentGradient` (gradient); `gap`, `width`, `gapsBetweenTabs`, `cornerRadius` (number); `position` (enum: left \| right \| top \| bottom); `length.totalProportion` (number). |
| `insertHint` | `on` (bool), `color` (str or `accent`), `gradient` (gradient). |
| `eventEffects` | list of `{ event, style, reach, mode, duration }`: `event` (enum: focus \| unfocus \| click \| scroll \| keypress \| urgent \| beat \| view), `style` (border style name or `none`), `reach` (enum: self \| neighbors \| all), `mode` (enum: once \| while), `duration` (number in seconds). |

### `gestures`

| Option | Type | Meaning |
| --- | --- | --- |
| `titlebarDrag` | enum: move-window \| scroll-view | Dragging a title bar. |
| `resizeTiledWindows` | bool | Resize tiled windows by dragging their edge. |
| `hotCorners.*` | hot-corner block | `enabled` plus `topLeft`, `topRight`, `bottomLeft`, `bottomRight` (bool). |
| `edgeSwitchColumns.*` | block | `enabled` (bool), `delayMs` (int), `monitorEdges` (enum: outer \| all). |
| `dndEdgeViewScroll.*`, `dndEdgeWorkspaceSwitch.*` | edge-scroll block | `triggerWidth`, `triggerHeight`, `delayMs`, `maxSpeed` (number). |
| `touchpad.*`, `touchscreen.*` | multi-touch block | See below. |

Multi-touch block leaves (used for both `touchpad` and `touchscreen`):

`enabled` (bool), `swipeFingers` (int), `pinchFingers` (int), `naturalSwipe` (bool), `horizontalSwipe` (enum: scroll-view \| off), `verticalSwipe` (enum: switch-workspace \| off), `pinch` (enum: toggle-overview \| off), `windowSwipeFingers` (int), `windowHorizontalSwipe` (enum: consume-or-expel \| off), `windowVerticalSwipe` (enum: move-window \| move-to-workspace \| off), `threeFingerTap`, `fourFingerTap`, `fiveFingerTap` (enum: off \| cycle-width \| kontrol-panel \| toggle-overview).

`longPressToMove` (bool) and `longPressMs` (int) are accepted only under `touchscreen`; setting them under `touchpad` is a schema error.

### `animations`

| Option | Type | Meaning |
| --- | --- | --- |
| `enabled` | bool | Enable animations. |
| `slowdown` | number | Slowdown factor. |
| `reduceMotion` | bool | Draw animated styles as still images. |
| `workspaceSwitch`, `windowOpen`, `horizontalViewMovement`, `windowMovement`, `windowResize`, `overviewZoom`, `overviewHover` | animation block | See below. |

Animation block leaves: `kind` (enum: spring \| easing), `dampingRatio`, `stiffness`, `epsilon` (spring; all three are required), `durationMs` (int), `curve` (enum: linear \| ease-out-quad \| ease-out-cubic \| ease-out-expo \| cubic-bezier), `bezier` (list of four numbers).

### `overview`, `overviewEffects`, `minimap`, `zoom`

`overview`: `on` (bool), `backdropDim` (number), `offscreenIndicators` (bool).

`overviewEffects`: `preset` (enum: none \| subtle \| default \| showy) plus the blocks `backdrop` (`blur`, `desaturate`, `tint`, `tintStrength`, `parallax`), `vignette` (`strength`, `radius`, `softness`, `shape` enum ellipse \| edges, `color`, `overWindows`), `shadows` (`strength`, `radius`, `offset`), `depth` (`fade`, `desaturate`, `reach`), `hover` (`lift`, `glow`, `glowRadius`, `glowColor`, `pulse`), `selection` (`glide`, `style`), `edgeGlow` (`strength`, `size`, `color`), `separators` (`reveal`), `ambient` (`style` enum stars \| motes, `density`, `speed`, `size`, `twinkle`, `opacity`, `color`) and `cascade` (`spread`, `origin` enum pointer \| selection). Every block except `selection` and `separators` also takes `on` (bool).

`minimap`: `on` (bool), `delayMs` (int), `size`, `maxWidth` (number), `workspaces` (enum: current \| adjacent \| all), `windows` (enum: live \| outlines), `shortcutHint` (bool).

`zoom`: `magnifier` (bool), `touchpadSpeed` (number).

### Named collections

| Option | Shape | Identity |
| --- | --- | --- |
| `borderStyles.<name>.layers` | list of layer | Collection keyed by style name. |
| `monitorProfiles.<name>` | `{ match, layout }` | Keyed by profile name. `match` leaves: `name` (str), `aspectRatioAbove`, `aspectRatioBelow` (number), `widthAbove`, `widthBelow`, `heightAbove`, `heightBelow` (int). `layout` uses the layout schema above. |
| `outputs.<name>` | `{ layout, hotCorners }` | Keyed by output name; both blocks use the schemas above. |
| `workspaces.<name>` | `{ openOnOutput, layout }` | Keyed by workspace name. |
| `windowRules` | list of window rule | Positional replacement. |
| `binds` | list of bind | Replaces all `binds` children, keyed by trigger. |

Layer leaves: `kind` (enum: gradient \| sweep \| comet \| glow \| ripple \| dashes \| pulse \| particles \| equalizer \| waveform \| spectrum \| shimmer \| bass-thump \| speed-lines \| scroll-trail \| bulge \| wavy \| elastic \| chevrons \| edge-flash \| gauge \| pulse-front \| wave \| draw-in \| fade-out), `colors` (list of colors or `accent`), `speed`, `width`, `opacity`, `angle`, `count`, `tail`, `dash`, `gap`, `rate`, `size`, `lifetime`, `thickness`, `sensitivity`, `smoothing`, `baseline`, `position` (number), `blend` (enum: normal \| add \| screen \| multiply), `direction` (enum: out \| up \| down \| along \| random), `burst` (int), `drives` (list of drive), `fireOn` (list of signal names). A drive has `setting`, `signal` (str) plus `amount`, `smooth` (number) and `curve` (enum: linear \| square \| sqrt \| invert).

Window rule leaves:

* Matching: `match` and `exclude` are lists of `{ appId, title, monitorProfile, output, isActive, isFocused, isActiveInColumn, isFloating, isUrgent, atStartup }`; strings are regular expressions, booleans select window state.
* Placement: `openOnOutput` (str), `openOnWorkspace` (str or int), `openAtColumn` (int), `openOnAllWorkspaces`, `openMaximized`, `openMaximizedToEdges`, `openFullscreen`, `openFloating`, `openFocused` (bool).
* Layout overrides: `defaultColumnWidth`, `defaultWindowHeight` (size), `columnPosition` (enum: start \| end), `groupAppWindows` (enum: off \| beside \| stack), `newWindowPlacement` (enum: column \| stack), `maxRowsPerColumn` (int), `floatChildWindows`, `manage`, `forceResizable` (bool), `defaultColumnDisplay` (enum: normal \| tabbed).
* Appearance: `opacity` (number), `minWidth`, `maxWidth`, `minHeight`, `maxHeight` (int), `focusRing`, `border` (border rule), `geometryCornerRadius` (number or `{ topLeft, topRight, bottomRight, bottomLeft }`), `clipToGeometry` (bool), `defaultFloatingPosition` (`{ x, y, relativeTo }`, with `relativeTo` one of top-left, top-right, bottom-left, bottom-right, top, bottom, left, right).

Bind leaves: `trigger` (str, e.g. `Mod+Return`), `repeat` (bool), `cooldownMs` (int), `hotkeyOverlayTitle` (str), `hotkeyOverlayHidden` (bool, writes a null title), and `action` with `name` (str), `args` (list of values) and `props` (attrset of values).

Value shorthands:

| Shape | Example |
| --- | --- |
| size | `0.5`, `640`, `{ proportion = 0.5; }`, `{ fixed = 960; }` |
| paint | `"#88c0d0"`, `"accent"`, or a gradient: `{ from = "#ffffff"; to = "#000000"; angle = 90; relativeTo = "window"; in = "oklab"; }` |
| gradient | `{ from = "#ffffff"; to = "#000000"; ... }`; `from` and `to` are explicit colors and are required. Optional `angle` (number), `relativeTo` (`window` or `workspace-view`) and `in` (e.g. `oklab`, `oklch shorter hue`). |
| color | CSS hex color or `accent` for focus ring, border, tab indicator and insert hint. |

### `taskbar`

All taskbar leaves are applied to `konveyor/taskbarrc`; omitted keys are untouched.

| Option | Type | Meaning |
| --- | --- | --- |
| `launchers` | list of str | Pinned launcher desktop files. |
| `placePinnedLaunches`, `showApps`, `autoIconSize`, `showSeparator`, `animations`, `attentionPulse`, `wheelCyclesTasks`, `showTooltips`, `onlyThisScreen`, `showFloating`, `showShortcutBadges`, `showWorkspaces`, `workspacesAfterTasks`, `showEmptyWorkspaces`, `wheelSwitchesWorkspaces` | bool | Toggle each taskbar behavior. |
| `iconSize`, `iconSpacing`, `buttonPadding`, `appNames`, `appNameWidth`, `highlightStyle`, `indicatorStyle`, `indicatorEdge`, `groupMode`, `activeClick`, `middleClick`, `pillContent` | int | Numeric taskbar settings. |

## Validation

`nix flake check` includes two settings checks: `nixSettings` evaluates the schema and generated operations, while `nixSettingsConfig` applies the example settings to the bundled `config.kdl` with `konveyor config set` and validates the result with `konveyor validate`. You can run the evaluation test directly with:

```sh
nix-instantiate --eval --strict --arg lib '(import <nixpkgs/lib>)' tests/nix/settings.nix
```
