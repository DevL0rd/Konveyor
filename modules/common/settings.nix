# Shared option schema for the NixOS and Home Manager modules.
#
# Every leaf defaults to null, which means "not managed by Nix". Explicit
# values (including false, 0, "" and []) are re-asserted on every switch by
# `konveyor config set`, which writes through the same config path as the
# settings UI.
{ lib, ... }:
let
  inherit (lib) types;

  camelToKebab = text:
    lib.concatMapStrings (char: if builtins.match "[A-Z]" char != null then "-" + lib.toLower char else char)
      (lib.stringToCharacters text);

  clean = value:
    if builtins.isAttrs value then
      let
        cleaned = lib.mapAttrs (name: item: clean item) (lib.filterAttrs (name: item: item != null) value);
      in lib.filterAttrs (name: item: item != { }) cleaned
    else if builtins.isList value then
      map clean value
    else
      value;

  opt = description: type: lib.mkOption { inherit description; type = types.nullOr type; default = null; };
  # Older lib.mkOption has no `required` argument; a throwing default gives
  # the same behaviour when a submodule field is mandatory.
  requiredOpt = description: type: lib.mkOption {
    inherit description;
    inherit type;
    default = throw ("required setting: " + description);
  };
  group = description: options: lib.mkOption {
    inherit description;
    type = types.submodule { inherit options; };
    default = { };
  };
  boolOpt = description: opt description types.bool;
  intOpt = description: opt description types.int;
  floatOpt = description: opt description types.number;
  strOpt = description: opt description types.str;
  enumOpt = values: description: opt description (types.enum values);
  listOpt = type: description: opt description (types.listOf type);
  valueType = types.oneOf [ types.bool types.int types.float types.str ];
  valueListOpt = description: listOpt valueType description;

  sizeType = types.oneOf [
    valueType
    (types.submodule {
      options = {
        proportion = floatOpt "Proportion of the available width or height.";
        fixed = floatOpt "Fixed size in logical pixels.";
      };
    })
  ];

  # Gradients are leaf KDL nodes with `from`/`to` properties. Requiring those
  # two fields here avoids emitting a gradient the config decoder would reject.
  gradientType = types.submodule {
    options = {
      from = requiredOpt "Explicit start color of the gradient." types.str;
      to = requiredOpt "Explicit end color of the gradient." types.str;
      angle = floatOpt "Gradient angle in degrees.";
      relativeTo = enumOpt [ "window" "workspace-view" ] "What the gradient angle is relative to.";
      "in" = strOpt "Gradient interpolation, e.g. `oklab`.";
    };
  };

  paintType = types.oneOf [ types.str gradientType ];

  matchType = types.submodule {
    options = {
      appId = strOpt "Regular expression for the app id.";
      title = strOpt "Regular expression for the window title.";
      monitorProfile = strOpt "Regular expression for the monitor profile name.";
      output = strOpt "Regular expression for the output name.";
      isActive = boolOpt "Match the active window.";
      isFocused = boolOpt "Match the focused window.";
      isActiveInColumn = boolOpt "Match the active window in its column.";
      isFloating = boolOpt "Match floating windows.";
      isUrgent = boolOpt "Match urgent windows.";
      atStartup = boolOpt "Match windows present at startup.";
    };
  };

  driveType = types.submodule {
    options = {
      setting = strOpt "Layer setting to drive, e.g. `width` or `color-mix`.";
      signal = strOpt "Signal to follow, e.g. `audio.bass`.";
      amount = floatOpt "Signal multiplier.";
      smooth = floatOpt "Smoothing time in seconds.";
      curve = enumOpt [ "linear" "square" "sqrt" "invert" ] "Drive curve.";
    };
  };

  layerKinds = [
    "gradient" "sweep" "comet" "glow" "ripple" "dashes" "pulse" "particles"
    "equalizer" "waveform" "spectrum" "shimmer" "bass-thump" "speed-lines"
    "scroll-trail" "bulge" "wavy" "elastic" "chevrons" "edge-flash" "gauge"
    "pulse-front" "wave" "draw-in" "fade-out"
  ];

  layerType = types.submodule {
    options = {
      kind = enumOpt layerKinds "Layer kind.";
      colors = valueListOpt "Up to eight colors, or `accent`.";
      speed = floatOpt "Animation speed.";
      width = floatOpt "Layer thickness.";
      opacity = floatOpt "Opacity from 0 to 1.";
      blend = enumOpt [ "normal" "add" "screen" "multiply" ] "Blend mode.";
      angle = floatOpt "Gradient angle.";
      count = intOpt "Number of comets, particles, bars or crests.";
      tail = floatOpt "Tail length.";
      dash = floatOpt "Dash length.";
      gap = floatOpt "Gap length.";
      rate = floatOpt "Particles per second.";
      size = floatOpt "Particle radius.";
      lifetime = floatOpt "Particle lifetime in seconds.";
      direction = enumOpt [ "out" "up" "down" "along" "random" ] "Particle direction.";
      burst = intOpt "Particles per firing.";
      thickness = floatOpt "Line thickness.";
      sensitivity = floatOpt "Signal sensitivity multiplier.";
      smoothing = floatOpt "Signal smoothing in seconds.";
      baseline = floatOpt "Idle signal level.";
      position = floatOpt "Position along the border.";
      drives = listOpt driveType "Signal-driven values on this layer.";
      fireOn = valueListOpt "Impulse signals that fire this layer.";
    };
  };

  borderRuleOptions = {
    on = boolOpt "Turn the block on or off.";
    width = floatOpt "Border width in logical pixels.";
    activeColor = strOpt "Color or `accent` for the active state.";
    inactiveColor = strOpt "Color or `accent` for the inactive state.";
    urgentColor = strOpt "Color or `accent` for the urgent state.";
    activeGradient = opt "Gradient for the active state." paintType;
    inactiveGradient = opt "Gradient for the inactive state." paintType;
    urgentGradient = opt "Gradient for the urgent state." paintType;
    activeStyle = strOpt "Border style name for the active state.";
    inactiveStyle = strOpt "Border style name for the inactive state.";
    urgentStyle = strOpt "Border style name for the urgent state.";
  };

  tabIndicatorOptions = {
    on = boolOpt "Turn the tab indicator on or off.";
    activeColor = strOpt "Active tab color or `accent`.";
    inactiveColor = strOpt "Inactive tab color or `accent`.";
    urgentColor = strOpt "Urgent tab color or `accent`.";
    activeGradient = opt "Active tab gradient." gradientType;
    inactiveGradient = opt "Inactive tab gradient." gradientType;
    urgentGradient = opt "Urgent tab gradient." gradientType;
    hideWhenSingleTab = boolOpt "Hide the indicator on a single tab.";
    placeWithinColumn = boolOpt "Draw the indicator inside the column.";
    gap = floatOpt "Gap between the column and the indicator.";
    width = floatOpt "Indicator width.";
    gapsBetweenTabs = floatOpt "Gap between tabs.";
    cornerRadius = floatOpt "Indicator corner radius.";
    position = enumOpt [ "left" "right" "top" "bottom" ] "Indicator position.";
    length = opt "Length settings." (types.submodule {
      options = { totalProportion = floatOpt "Share of the border covered by the indicator."; };
    });
  };

  insertHintOptions = {
    on = boolOpt "Turn the insert hint on or off.";
    color = strOpt "Hint color or `accent`.";
    gradient = opt "Hint gradient." gradientType;
  };

  eventEffectType = types.submodule {
    options = {
      event = enumOpt [ "focus" "unfocus" "click" "scroll" "keypress" "urgent" "beat" "view" ] "Triggering event.";
      style = strOpt "Border style name, or `none`.";
      reach = enumOpt [ "self" "neighbors" "all" ] "Which windows play the effect.";
      mode = enumOpt [ "once" "while" ] "Play once or while the event continues.";
      duration = floatOpt "Effect duration in seconds.";
    };
  };

  animationOptions = {
    kind = enumOpt [ "spring" "easing" ] "Spring or easing params.";
    dampingRatio = floatOpt "Spring damping ratio.";
    stiffness = floatOpt "Spring stiffness.";
    epsilon = floatOpt "Spring rest threshold.";
    durationMs = floatOpt "Easing duration in milliseconds.";
    curve = enumOpt [ "linear" "ease-out-quad" "ease-out-cubic" "ease-out-expo" "cubic-bezier" ] "Easing curve.";
    bezier = valueListOpt "Four cubic-bezier control point coordinates.";
  };

  # decodeSpring needs all three spring properties, and decodeCurve needs four
  # coordinates for cubic-bezier. Catch both before writing a broken config.
  animationType = types.addCheck (types.submodule { options = animationOptions; }) (value:
    if (value.kind or null) == "spring" then
      value.dampingRatio != null && value.stiffness != null && value.epsilon != null
    else if (value.curve or null) == "cubic-bezier" then
      (value.bezier or null) != null && builtins.length value.bezier == 4
    else
      true);

  multiTouchOptions = {
    enabled = boolOpt "Enable this input device.";
    swipeFingers = intOpt "Fingers for a swipe.";
    pinchFingers = intOpt "Fingers for a pinch.";
    naturalSwipe = boolOpt "Use natural scrolling direction.";
    horizontalSwipe = enumOpt [ "scroll-view" "off" ] "Horizontal swipe action.";
    verticalSwipe = enumOpt [ "switch-workspace" "off" ] "Vertical swipe action.";
    pinch = enumOpt [ "toggle-overview" "off" ] "Pinch action.";
    windowSwipeFingers = intOpt "Fingers for a window swipe.";
    windowHorizontalSwipe = enumOpt [ "consume-or-expel" "off" ] "Window horizontal swipe action.";
    windowVerticalSwipe = enumOpt [ "move-window" "move-to-workspace" "off" ] "Window vertical swipe action.";
    threeFingerTap = enumOpt [ "off" "cycle-width" "kontrol-panel" "toggle-overview" ] "Three-finger tap action.";
    fourFingerTap = enumOpt [ "off" "cycle-width" "kontrol-panel" "toggle-overview" ] "Four-finger tap action.";
    fiveFingerTap = enumOpt [ "off" "cycle-width" "kontrol-panel" "toggle-overview" ] "Five-finger tap action.";
  };

  # The decoder only registers these handlers for touchscreen devices.
  touchscreenOptions = multiTouchOptions // {
    longPressToMove = boolOpt "Lift a window after a long press.";
    longPressMs = intOpt "Long press delay in milliseconds.";
  };

  hotCornerOptions = {
    enabled = boolOpt "Enable hot corners.";
    topLeft = boolOpt "Top-left corner.";
    topRight = boolOpt "Top-right corner.";
    bottomLeft = boolOpt "Bottom-left corner.";
    bottomRight = boolOpt "Bottom-right corner.";
  };

  edgeScrollOptions = {
    triggerWidth = floatOpt "Width of the drag edge.";
    triggerHeight = floatOpt "Height of the drag edge.";
    delayMs = floatOpt "Delay before scrolling starts.";
    maxSpeed = floatOpt "Maximum scroll speed.";
  };

  layoutOptions = {
    fixedWorkspaceCount = intOpt "Number of fixed workspaces per monitor (0 for dynamic).";
    horizontalDesktops = boolOpt "Lay out KDE desktops horizontally.";
    wrapWorkspaces = boolOpt "Wrap workspaces.";
    wrapColumns = boolOpt "Wrap columns.";
    gaps = floatOpt "Gaps between windows in logical pixels.";
    centerFocusedColumn = enumOpt [ "never" "always" "on-overflow" ] "Center the focused column.";
    newColumnPosition = enumOpt [ "left" "right" ] "Where new columns open.";
    alwaysExpandSingleColumn = boolOpt "Stretch a lone column to the full width.";
    alwaysCenterSingleColumn = boolOpt "Center a lone column.";
    emptyWorkspaceAboveFirst = boolOpt "Keep an empty workspace above the first.";
    defaultColumnDisplay = enumOpt [ "normal" "tabbed" ] "Default column display.";
    presetColumnWidths = listOpt sizeType "Preset column widths.";
    defaultColumnWidth = opt "Default column width; use {} to let the app choose." sizeType;
    rememberWindowSizes = boolOpt "Remember window sizes.";
    rememberWindowPositions = boolOpt "Remember window positions.";
    restoreWindowsAtLogin = boolOpt "Restore the places of the windows that reopen at login.";
    groupAppWindows = enumOpt [ "off" "beside" "stack" ] "Group windows of the same app.";
    maxRowsPerColumn = intOpt "Maximum rows per column.";
    newWindowPlacement = enumOpt [ "column" "stack" ] "Where new windows open.";
    floatChildWindows = boolOpt "Float later windows of an app.";
    presetWindowHeights = listOpt sizeType "Preset window heights.";
    struts = group "Screen edge struts." {
      left = floatOpt "Left strut.";
      right = floatOpt "Right strut.";
      top = floatOpt "Top strut.";
      bottom = floatOpt "Bottom strut.";
    };
    focusRing = group "Focus ring." borderRuleOptions;
    border = group "Window border." borderRuleOptions;
    eventEffects = listOpt eventEffectType "Border styles played on events.";
    tabIndicator = group "Tab indicator." tabIndicatorOptions;
    insertHint = group "Insert hint." insertHintOptions;
    backgroundColor = strOpt "Layout background color.";
  };

  floatingPositionType = types.submodule {
    options = {
      # The decoder requires both coordinates as properties.
      x = requiredOpt "Horizontal offset." types.number;
      y = requiredOpt "Vertical offset." types.number;
      relativeTo = enumOpt [
        "top-left" "top-right" "bottom-left" "bottom-right" "top" "bottom" "left" "right"
      ] "Reference corner or edge.";
    };
  };

  cornerRadiusType = types.oneOf [
    valueType
    (types.submodule {
      options = {
        # The decoder accepts either one radius or all four as arguments.
        topLeft = requiredOpt "Top-left radius." types.number;
        topRight = requiredOpt "Top-right radius." types.number;
        bottomRight = requiredOpt "Bottom-right radius." types.number;
        bottomLeft = requiredOpt "Bottom-left radius." types.number;
      };
    })
  ];

  windowRuleType = types.submodule {
    options = {
      match = listOpt matchType "Conditions that select a window.";
      exclude = listOpt matchType "Conditions that exclude a window.";
      defaultColumnWidth = opt "Default column width for matching windows." sizeType;
      defaultWindowHeight = opt "Default window height for matching windows." sizeType;
      openOnOutput = strOpt "Output to open on.";
      openOnWorkspace = opt "Workspace name or index to open on." valueType;
      openAtColumn = intOpt "Column index to open in.";
      openOnAllWorkspaces = boolOpt "Show on every workspace.";
      openMaximized = boolOpt "Open maximized.";
      openMaximizedToEdges = boolOpt "Open maximized to edges.";
      openFullscreen = boolOpt "Open fullscreen.";
      openFloating = boolOpt "Open floating.";
      openFocused = boolOpt "Open focused.";
      manage = boolOpt "Let Konveyor tile the window.";
      columnPosition = enumOpt [ "start" "end" ] "Pin to a column edge.";
      groupAppWindows = enumOpt [ "off" "beside" "stack" ] "Group windows of the same app.";
      newWindowPlacement = enumOpt [ "column" "stack" ] "Where new windows open.";
      maxRowsPerColumn = intOpt "Maximum rows per column.";
      floatChildWindows = boolOpt "Float later windows of the app.";
      forceResizable = boolOpt "Force resizing of the window.";
      opacity = floatOpt "Window opacity from 0 to 1.";
      minWidth = intOpt "Minimum width.";
      maxWidth = intOpt "Maximum width.";
      minHeight = intOpt "Minimum height.";
      maxHeight = intOpt "Maximum height.";
      focusRing = group "Rule-specific focus ring." borderRuleOptions;
      border = group "Rule-specific border." borderRuleOptions;
      geometryCornerRadius = opt "Rounded window corners." cornerRadiusType;
      clipToGeometry = boolOpt "Clip the window to rounded corners.";
      defaultColumnDisplay = enumOpt [ "normal" "tabbed" ] "Default column display.";
      defaultFloatingPosition = opt "Floating position." floatingPositionType;
    };
  };

  actionType = types.submodule {
    options = {
      name = strOpt "Action name, e.g. `focus-column-left`.";
      args = valueListOpt "Action arguments.";
      props = opt "Action properties." (types.attrsOf valueType);
    };
  };

  bindType = types.submodule {
    options = {
      trigger = strOpt "Key or mouse trigger, e.g. `Mod+Return`.";
      repeat = boolOpt "Repeat while held.";
      cooldownMs = intOpt "Cooldown in milliseconds.";
      hotkeyOverlayTitle = strOpt "Title in the shortcut cheat sheet.";
      hotkeyOverlayHidden = boolOpt "Hide from the shortcut cheat sheet.";
      action = opt "Action to run." actionType;
    };
  };

  settingsOptions = {
    hideDesktopWidgets = boolOpt "Hide desktop widgets under windows.";
    fillPanelsOnMaximize = boolOpt "Stretch panels while a window is maximized to edges.";
    disableMinimize = boolOpt "Stop windows from being minimized.";
    audioBeatThreshold = floatOpt "Audio beat threshold from 1 to 4.";
    configNotificationDisableFailed = boolOpt "Suppress notifications about failed config loads.";

    experiments = group "Experimental features." {
      preventFullscreenMinimize = boolOpt "Do not minimize fullscreen windows.";
      preventFullscreenExit = boolOpt "Do not exit fullscreen unexpectedly.";
      peekDesktop = group "Peek at the desktop while Meta is held." {
        on = boolOpt "Turn peek-desktop on or off.";
        delayMs = intOpt "Delay before fading other windows.";
      };
    };

    input = group "Focus and modifier key behavior." {
      focusFollowsMouse = boolOpt "Focus windows under the pointer.";
      warpMouseToFocus = boolOpt "Warp the pointer to the focused window.";
      warpMouseMode = enumOpt [ "separate" "center-xy" "center-xy-always" ] "Pointer warp mode.";
      workspaceAutoBackAndForth = boolOpt "Return to the previous workspace automatically.";
      focusKeysFollowMouse = boolOpt "Focus keys follow the pointer.";
      modKey = strOpt "Modifier used for Konveyor binds.";
    };

    layout = group "Main layout settings." layoutOptions;

    gestures = group "Gesture settings." {
      hotCorners = group "Hot corners." hotCornerOptions;
      edgeSwitchColumns = group "Switch columns at screen edges." {
        enabled = boolOpt "Enable edge column switching.";
        delayMs = intOpt "Hover delay before switching.";
        monitorEdges = enumOpt [ "outer" "all" ] "Which monitor edges to use.";
      };
      titlebarDrag = enumOpt [ "move-window" "scroll-view" ] "What dragging a title bar does.";
      resizeTiledWindows = boolOpt "Resize tiled windows by dragging their edge.";
      dndEdgeViewScroll = group "Drag-and-drop view scrolling." edgeScrollOptions;
      dndEdgeWorkspaceSwitch = group "Drag-and-drop workspace switching." edgeScrollOptions;
      touchpad = group "Touchpad gestures." multiTouchOptions;
      touchscreen = group "Touchscreen gestures." touchscreenOptions;
    };

    animations = group "Animation settings." {
      enabled = boolOpt "Enable animations.";
      slowdown = floatOpt "Animation slowdown factor.";
      workspaceSwitch = opt "Workspace switch animation." animationType;
      windowOpen = opt "Window open animation." animationType;
      horizontalViewMovement = opt "Horizontal view movement animation." animationType;
      windowMovement = opt "Window movement animation." animationType;
      windowResize = opt "Window resize animation." animationType;
      overviewZoom = opt "Overview zoom animation." animationType;
      overviewHover = opt "Overview hover animation." animationType;
      reduceMotion = boolOpt "Draw animated styles still.";
    };

    overview = group "Overview settings." {
      on = boolOpt "Turn the overview on or off.";
      backdropDim = floatOpt "Wallpaper darkening from 0 to 1.";
      offscreenIndicators = boolOpt "Show indicators for windows outside the view.";
    };

    overviewEffects = group "Overview looks." {
      preset = enumOpt [ "none" "subtle" "default" "showy" ] "Preset the blocks below override.";
      backdrop = group "Wallpaper backdrop." {
        on = boolOpt "Turn the effect on or off.";
        blur = floatOpt "Blur from 0 to 1.";
        desaturate = floatOpt "Desaturation from 0 to 1.";
        tint = opt "Tint color." paintType;
        tintStrength = floatOpt "Tint strength from 0 to 1.";
        parallax = floatOpt "Parallax from 0 to 0.1.";
      };
      vignette = group "Vignette." {
        on = boolOpt "Turn the effect on or off.";
        strength = floatOpt "Strength from 0 to 1.";
        radius = floatOpt "Radius from 0 to 1.5.";
        softness = floatOpt "Softness from 0.05 to 1.5.";
        shape = enumOpt [ "ellipse" "edges" ] "Vignette shape.";
        color = opt "Vignette color." paintType;
        overWindows = boolOpt "Draw the vignette over windows.";
      };
      shadows = group "Window shadows." {
        on = boolOpt "Turn the effect on or off.";
        strength = floatOpt "Strength from 0 to 1.";
        radius = floatOpt "Radius from 0 to 128.";
        offset = floatOpt "Offset from -64 to 64.";
      };
      depth = group "Depth." {
        on = boolOpt "Turn the effect on or off.";
        fade = floatOpt "Fade from 0 to 1.";
        desaturate = floatOpt "Desaturation from 0 to 1.";
        reach = floatOpt "Reach from 0 to 4.";
      };
      hover = group "Hovered window." {
        on = boolOpt "Turn the effect on or off.";
        lift = floatOpt "Lift from 0 to 0.1.";
        glow = floatOpt "Glow from 0 to 1.";
        glowRadius = floatOpt "Glow radius from 0 to 96.";
        glowColor = opt "Glow color." paintType;
        pulse = boolOpt "Pulse the glow.";
      };
      selection = group "Selection ring." {
        glide = boolOpt "Glide the ring between windows.";
        style = strOpt "Border style name for the ring.";
      };
      edgeGlow = group "Edge glow." {
        on = boolOpt "Turn the effect on or off.";
        strength = floatOpt "Strength from 0 to 1.";
        size = floatOpt "Size from 8 to 256.";
        color = opt "Glow color." paintType;
      };
      separators = group "Workspace separators." {
        reveal = boolOpt "Reveal separators as you zoom out.";
      };
      ambient = group "Ambient particles." {
        on = boolOpt "Turn the effect on or off.";
        style = enumOpt [ "stars" "motes" ] "Particle style.";
        density = floatOpt "Density from 0 to 1.";
        speed = floatOpt "Speed from 0 to 2.";
        size = floatOpt "Size from 0.5 to 6.";
        twinkle = floatOpt "Twinkle from 0 to 1.";
        opacity = floatOpt "Opacity from 0 to 1.";
        color = opt "Particle color." paintType;
      };
      cascade = group "Cascade." {
        on = boolOpt "Turn the effect on or off.";
        spread = floatOpt "Spread from 0 to 0.6.";
        origin = enumOpt [ "pointer" "selection" ] "Where the cascade starts.";
      };
    };

    minimap = group "Minimap shown while Meta is held." {
      on = boolOpt "Turn the minimap on or off.";
      delayMs = intOpt "Delay before the minimap shows.";
      size = floatOpt "Window scale from 0.05 to 0.5.";
      maxWidth = floatOpt "Largest share of the screen width from 0.1 to 1.";
      workspaces = enumOpt [ "current" "adjacent" "all" ] "Workspaces shown.";
      windows = enumOpt [ "live" "outlines" ] "How windows are drawn.";
      shortcutHint = boolOpt "Show the overview shortcut hint.";
    };

    zoom = group "Meta+Ctrl zoom settings." {
      magnifier = boolOpt "Magnify the screen when zooming in past the workspace.";
      touchpadSpeed = floatOpt "Zoom per pixel of two-finger scroll from 0.0005 to 0.05.";
    };

    borderStyles = opt "Named animated border styles." (types.attrsOf (types.submodule {
      options = { layers = listOpt layerType "Layers drawn bottom to top."; };
    }));

    monitorProfiles = opt "Layout overrides matched by monitor properties." (types.attrsOf (types.submodule {
      options = {
        match = opt "Monitor match properties." (types.submodule {
          options = {
            name = strOpt "Output name pattern.";
            aspectRatioAbove = floatOpt "Minimum aspect ratio.";
            aspectRatioBelow = floatOpt "Maximum aspect ratio.";
            widthAbove = intOpt "Minimum width.";
            widthBelow = intOpt "Maximum width.";
            heightAbove = intOpt "Minimum height.";
            heightBelow = intOpt "Maximum height.";
          };
        });
        layout = group "Layout overrides." layoutOptions;
      };
    }));

    outputs = opt "Per-output layout overrides." (types.attrsOf (types.submodule {
      options = {
        layout = group "Layout overrides." layoutOptions;
        hotCorners = group "Hot corner overrides." hotCornerOptions;
      };
    }));

    workspaces = opt "Named workspaces." (types.attrsOf (types.submodule {
      options = {
        openOnOutput = strOpt "Output this workspace opens on.";
        layout = group "Layout overrides." layoutOptions;
      };
    }));

    windowRules = listOpt windowRuleType "Rules that override settings per window.";
    binds = listOpt bindType "Keyboard, mouse and touchpad bindings.";

    taskbar = group "Taskbar settings stored in taskbarrc." {
      launchers = listOpt types.str "Pinned launcher desktop file names.";
      placePinnedLaunches = boolOpt "Place pinned launches in the taskbar.";
      showApps = boolOpt "Show the applications launcher.";
      autoIconSize = boolOpt "Scale icons automatically.";
      iconSize = intOpt "Taskbar icon size.";
      iconSpacing = intOpt "Spacing between icons.";
      buttonPadding = intOpt "Button padding.";
      appNames = intOpt "Show application names.";
      appNameWidth = intOpt "Application name width.";
      highlightStyle = intOpt "Highlight style.";
      indicatorStyle = intOpt "Indicator style.";
      indicatorEdge = intOpt "Indicator edge.";
      showSeparator = boolOpt "Show a separator between launchers and tasks.";
      animations = boolOpt "Enable taskbar animations.";
      attentionPulse = boolOpt "Pulse windows that need attention.";
      groupMode = intOpt "Task grouping mode.";
      activeClick = intOpt "Click behavior for active tasks.";
      middleClick = intOpt "Middle click behavior.";
      wheelCyclesTasks = boolOpt "Cycle tasks with the wheel.";
      showTooltips = boolOpt "Show tooltips.";
      onlyThisScreen = boolOpt "Show only tasks on this screen.";
      showFloating = boolOpt "Show floating windows.";
      showShortcutBadges = boolOpt "Show shortcut badges.";
      showWorkspaces = boolOpt "Show workspace buttons.";
      workspacesAfterTasks = boolOpt "Place workspaces after tasks.";
      pillContent = intOpt "Workspace pill content.";
      showEmptyWorkspaces = boolOpt "Show empty workspaces.";
      wheelSwitchesWorkspaces = boolOpt "Switch workspaces with the wheel.";
    };
  };

  flagNames = [
    "focus-follows-mouse" "warp-mouse-to-focus" "workspace-auto-back-and-forth" "focus-keys-follow-mouse"
    "always-expand-single-column" "always-center-single-column" "empty-workspace-above-first"
    "horizontal-desktops" "wrap-workspaces" "wrap-columns" "remember-window-sizes" "remember-window-positions"
    "restore-windows-at-login"
    "float-child-windows" "reduce-motion" "natural-swipe" "long-press-to-move" "hide-desktop-widgets"
    "fill-panels-on-maximize" "disable-minimize" "prevent-fullscreen-minimize" "prevent-fullscreen-exit"
    "top-left" "top-right" "bottom-left" "bottom-right"
  ];
  sizeListNames = [ "presetColumnWidths" "presetWindowHeights" ];
  animationNames = [ "workspaceSwitch" "windowOpen" "horizontalViewMovement" "windowMovement" "windowResize" "overviewZoom" "overviewHover" ];
  ruleBlockNames = [ "focusRing" "border" ];
  scopeBlockNames = ruleBlockNames ++ [ "tabIndicator" "insertHint" ];
  collectionNames = [ "borderStyles" "monitorProfiles" "outputs" "workspaces" "windowRules" "binds" "eventEffects" ];

  isAttrs = builtins.isAttrs;
  isRawNode = value: isAttrs value && (value ? args || value ? props);
  isSize = value: isAttrs value && (value ? proportion || value ? fixed);
  isGradient = value: isAttrs value && value ? from && value ? to;
  isEmptyAttrs = value: isAttrs value && value == { };

  node = name: args: props: children:
    let
      result = { inherit name args props; };
    in
    if children == null then result else result // { inherit children; };

  mapProps = props: lib.mapAttrs' (name: value: lib.nameValuePair (camelToKebab name) value) props;

  # Gradients must be leaf nodes whose settings are KDL properties.
  gradientNode = name: value:
    node (camelToKebab name) [ ] (mapProps (lib.filterAttrs (key: item: item != null) {
      from = value.from or null;
      to = value.to or null;
      angle = value.angle or null;
      relativeTo = value.relativeTo or null;
      "in" = value."in" or null;
    })) null;

  # Leaf nodes whose decoder reads properties instead of children.
  propsNode = name: value: node (camelToKebab name) [ ] (mapProps (clean value)) null;

  cornerRadiusNode = name: value:
    node (camelToKebab name) (
      if isAttrs value then [
        value.topLeft
        value.topRight
        value.bottomRight
        value.bottomLeft
      ] else [ value ]
    ) { } null;

  valueToNode = name: value:
    let
      n = camelToKebab name;
    in
    if isGradient value then
      gradientNode name value
    else if isRawNode value then
      node n (value.args or [ ]) (mapProps (value.props or { }))
        (if value ? children then map (child: valueToNode (child.name or "child") child) value.children else null)
    else if isAttrs value then
      node n [ ] { } (attrsToNodes value)
    else if builtins.isList value then
      node n value { } null
    else
      node n [ value ] { } null;

  attrsToNode = name: value:
    let
      n = camelToKebab name;
      onChild = if isAttrs value && value ? on then [ (node (if value.on then "on" else "off") [ ] { } null) ] else [ ];
      rest = if isAttrs value && value ? on then builtins.removeAttrs value [ "on" ] else value;
    in
    if isRawNode rest then
      node n (rest.args or [ ]) (mapProps (rest.props or { }))
        (if rest ? children then map (child: valueToNode (child.name or "child") child) rest.children else null)
    else
      node n [ ] { } (onChild ++ attrsToNodes rest);

  sizeItemNode = item:
    if isAttrs item then
      let entries = lib.attrsToList item; in
      if entries == [ ] then node "proportion" [ 0.5 ] { } null else valueToNode (builtins.head entries).name (builtins.head entries).value
    else
      node "proportion" [ item ] { } null;

  sizeListNode = name: items: node (camelToKebab name) [ ] { } (map sizeItemNode items);

  attrsToNodes = attrs:
    lib.concatMap
      (entry:
        let
          name = entry.name;
          value = entry.value;
        in
        if value == null || isEmptyAttrs value then [ ]
        else if name == "eventEffects" then map eventEffectNode value
        else if isGradient value then [ (gradientNode name value) ]
        else if isSize value then [ (node (camelToKebab name) [ ] { } [ (sizeItemNode value) ]) ]
        else if name == "defaultFloatingPosition" then [ (propsNode name value) ]
        else if name == "geometryCornerRadius" then [ (cornerRadiusNode name value) ]
        else if name == "length" && isAttrs value then
          [ (node "length" [ ] { "total-proportion" = value.totalProportion or null; } null) ]
        else if builtins.elem name scopeBlockNames then [ (attrsToNode name value) ]
        else if builtins.elem name sizeListNames then [ (sizeListNode name value) ]
        else if builtins.elem name animationNames then [ (animationNode name value) ]
        else if isAttrs value then [ (attrsToNode name value) ]
        else if builtins.isBool value && builtins.elem (camelToKebab name) flagNames then [ (node (camelToKebab name) [ ] { } null) ]
        else [ (valueToNode name value) ])
      (lib.attrsToList (clean attrs));

  eventEffectNode = effect:
    node "on" [ effect.event (effect.style or "none") ]
      (lib.filterAttrs (name: value: value != null) {
        reach = effect.reach or null;
        mode = effect.mode or null;
        duration = effect.duration or null;
      }) null;

  animationNode = name: value:
    let
      n = camelToKebab name;
      kind = if (value.kind or null) == null then "easing" else value.kind;
      missingSpring = kind == "spring" && (
        (value.dampingRatio or null) == null || (value.stiffness or null) == null || (value.epsilon or null) == null);
      badBezier = (value.curve or null) == "cubic-bezier"
        && ((value.bezier or null) == null || builtins.length value.bezier != 4);
    in
    if missingSpring then
      throw ("spring animation " + name + " needs dampingRatio, stiffness and epsilon")
    else if badBezier then
      throw ("cubic-bezier animation " + name + " needs four bezier coordinates")
    else if kind == "spring" then
      node n [ ] { } [
        (node "spring" [ ] (lib.filterAttrs (key: item: item != null) {
          "damping-ratio" = value.dampingRatio or null;
          stiffness = value.stiffness or null;
          epsilon = value.epsilon or null;
        }) null)
      ]
    else
      node n [ ] { } (
        lib.optional ((value.durationMs or null) != null) (node "duration-ms" [ value.durationMs ] { } null)
        ++ lib.optional ((value.curve or null) != null) (node "curve" ([ value.curve ] ++ (value.bezier or [ ])) { } null)
      );

  matchNode = name: match: node name [ ] (mapProps (clean match)) null;

  ruleNode = rule:
    let
      special = {
        match = map (matchNode "match") (rule.match or [ ]);
        exclude = map (matchNode "exclude") (rule.exclude or [ ]);
      };
      rest = builtins.removeAttrs (clean rule) [ "match" "exclude" ];
    in
    node "window-rule" [ ] { } (special.match ++ special.exclude ++ attrsToNodes rest);

  styleNode = name: style:
    node "border-style" [ name ] { } (map layerNode (style.layers or [ ]));

  layerNode = layer:
    let
      ignored = [ "kind" "colors" "drives" "fireOn" ];
      # The config decoder requires layer settings to be child nodes, not
      # properties on the `layer` node itself.
      settings = map (entry: valueToNode entry.name entry.value) (lib.attrsToList (clean (builtins.removeAttrs layer ignored)));
      children =
        settings
        ++ lib.optional (layer.colors or null != null) (node "colors" layer.colors { } null)
        ++ map driveNode (layer.drives or [ ])
        ++ lib.optional (layer.fireOn or null != null) (node "fire-on" layer.fireOn { } null);
    in
    node "layer" [ layer.kind ] { } children;

  driveNode = drive:
    node "drive" [ drive.setting drive.signal ] (mapProps (clean (builtins.removeAttrs drive [ "setting" "signal" ]))) null;

  profileNode = name: profile:
    node "monitor-profile" [ name ] { } (
      lib.optional (profile.match or null != null) (node "match" [ ] (mapProps (clean profile.match)) null)
      ++ (if profile.layout or null != null then [ (node "layout" [ ] { } (attrsToNodes profile.layout)) ] else [ ])
    );

  hotCornersNode = value:
    let
      off = lib.optional ((value.enabled or null) == false) (node "off" [ ] { } null);
      rest = builtins.removeAttrs value [ "enabled" ];
    in
    node "hot-corners" [ ] { } (off ++ attrsToNodes rest);

  outputNode = name: output:
    node "output" [ name ] { } (
      (if output.layout or null != null then [ (node "layout" [ ] { } (attrsToNodes output.layout)) ] else [ ])
      ++ (if output.hotCorners or null != null then [ (hotCornersNode output.hotCorners) ] else [ ])
    );

  workspaceNode = name: workspace:
    node "workspace" [ name ] { } (
      lib.optional (workspace.openOnOutput or null != null) (node "open-on-output" [ workspace.openOnOutput ] { } null)
      ++ (if workspace.layout or null != null then [ (node "layout" [ ] { } (attrsToNodes workspace.layout)) ] else [ ])
    );

  bindNode = bind:
    let
      hidden = bind.hotkeyOverlayHidden or false;
      baseProps = lib.filterAttrs (name: value: value != null) {
        repeat = bind.repeat or null;
        "cooldown-ms" = bind.cooldownMs or null;
      };
      # A null title is how the decoder represents a hidden overlay entry.
      overlayProps =
        if hidden then
          { "hotkey-overlay-title" = null; }
        else if (bind.hotkeyOverlayTitle or null) != null then
          { "hotkey-overlay-title" = bind.hotkeyOverlayTitle; }
        else
          { };
      action = bind.action or { };
      actionProps = action.props or { };
    in
    node (bind.trigger or "unknown") [ ] (baseProps // overlayProps) [
      (node (action.name or "none") (action.args or [ ]) (mapProps actionProps) null)
    ];

  setValueOp = path: args: props: { op = "setValue"; inherit path args props; };
  setFlagOp = path: enabled: { op = "setFlag"; inherit path enabled; };
  toggleOp = path: enabled: { op = "setToggle"; inherit path enabled; };
  setNodeOp = path: value: { op = "setNode"; inherit path; node = value; };
  setCollectionOp = parent: name: key: nodes: { op = "setCollection"; inherit parent name key nodes; };

  collectionOps = name: value:
    if name == "borderStyles" then
      [ (setCollectionOp "" "border-style" "args.0" (lib.mapAttrsToList styleNode (clean value))) ]
    else if name == "monitorProfiles" then
      [ (setCollectionOp "" "monitor-profile" "args.0" (lib.mapAttrsToList profileNode (clean value))) ]
    else if name == "outputs" then
      [ (setCollectionOp "" "output" "args.0" (lib.mapAttrsToList outputNode (clean value))) ]
    else if name == "workspaces" then
      [ (setCollectionOp "" "workspace" "args.0" (lib.mapAttrsToList workspaceNode (clean value))) ]
    else if name == "windowRules" then
      [ (setCollectionOp "" "window-rule" "index" (map ruleNode (clean value))) ]
    else if name == "binds" then
      [ (setCollectionOp "binds" "*" "name" (map bindNode (clean value))) ]
    else
      [ (setCollectionOp "layout" "on" "args.0" (map eventEffectNode (clean value))) ];

  animationGroupOps = path: value:
    let
      params = lib.filterAttrs (name: item: builtins.elem name animationNames) value;
      rest = builtins.removeAttrs value ([ "enabled" ] ++ animationNames);
      enabledOp = if value.enabled or null == null then [ ] else [ (setFlagOp (path + "/off") (!(value.enabled))) ];
    in
    enabledOp
    ++ lib.mapAttrsToList (name: item: setNodeOp (path + "/" + camelToKebab name) (animationNode name item)) params
    ++ walk path rest;

  hotCornerOps = path: value:
    if (value.enabled or null) == false then
      [ (setNodeOp path (hotCornersNode value)) ]
    else
      lib.optional (value.enabled or null == true) (setFlagOp (path + "/off") false)
      ++ walk path (builtins.removeAttrs value [ "enabled" ]);

  edgeSwitchOps = path: value:
    lib.optional ((value.enabled or null) != null) (toggleOp path value.enabled)
    ++ walk path (builtins.removeAttrs value [ "enabled" ]);

  touchOps = path: value:
    lib.optional (value.enabled or null != null) (setFlagOp (path + "/off") (!(value.enabled)))
    ++ walk path (builtins.removeAttrs value [ "enabled" ]);

  peekOps = path: value:
    lib.optional (value.on or null != null) (toggleOp path value.on)
    ++ walk path (builtins.removeAttrs value [ "on" ]);

  inputOps = path: value:
    let
      enabled = value.warpMouseToFocus or null;
      mode = value.warpMouseMode or null;
      warpPath = path + "/warp-mouse-to-focus";
    in
    lib.optional (enabled == false) (setFlagOp warpPath false)
    ++ lib.optional (enabled == true && (mode == null || mode == "separate")) (setFlagOp warpPath true)
    ++ lib.optional (enabled != false && mode != null && mode != "separate") (setValueOp warpPath [ ] { mode = mode; })
    ++ walk path (builtins.removeAttrs value [ "warpMouseToFocus" "warpMouseMode" ]);

  walk = prefix: attrs:
    lib.concatMap
      (entry:
        let
          name = entry.name;
          value = entry.value;
          n = camelToKebab name;
          path = if prefix == "" then n else prefix + "/" + n;
        in
        if value == null || isEmptyAttrs value then [ ]
        else if builtins.elem name collectionNames then collectionOps name value
        else if name == "animations" then animationGroupOps path value
        else if name == "hotCorners" then hotCornerOps path value
        else if name == "edgeSwitchColumns" then edgeSwitchOps path value
        else if name == "touchpad" || name == "touchscreen" then touchOps path value
        else if name == "peekDesktop" then peekOps path value
        else if name == "input" then inputOps path value
        else if name == "configNotificationDisableFailed" then
          [ (setFlagOp "config-notification/disable-failed" value) ]
        else if isGradient value then [ (setNodeOp path (gradientNode name value)) ]
        else if builtins.elem name [ "defaultColumnWidth" "defaultWindowHeight" ] then
          [ (setNodeOp path (node n [ ] { } [ (sizeItemNode value) ])) ]
        else if name == "defaultFloatingPosition" then [ (setNodeOp path (propsNode name value)) ]
        else if name == "geometryCornerRadius" then [ (setNodeOp path (cornerRadiusNode name value)) ]
        else if name == "length" && isAttrs value then
          [ (setNodeOp path (node "length" [ ] { "total-proportion" = value.totalProportion or null; } null)) ]
        else if isAttrs value && value ? on then
          [ (toggleOp path value.on) ] ++ walk path (builtins.removeAttrs value [ "on" ])
        else if builtins.isBool value && builtins.elem n flagNames then [ (setFlagOp path value) ]
        else if isAttrs value then
          if isRawNode value || isSize value then [ (setNodeOp path (attrsToNode name value)) ] else walk path value
        else if builtins.isList value then
          if builtins.elem name sizeListNames then [ (setNodeOp path (sizeListNode name value)) ] else [ (setNodeOp path (valueToNode name value)) ]
        else [ (setValueOp path [ value ] { }) ])
      (lib.attrsToList (clean attrs));

  toOperations = settings:
    let
      cfg = clean settings;
    in
    {
      config = walk "" (builtins.removeAttrs cfg [ "taskbar" ]);
      taskbar = cfg.taskbar or { };
    };
in
{
  inherit settingsOptions toOperations camelToKebab;
}
