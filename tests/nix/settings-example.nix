# A settings value that exercises every declarative leaf shape used by the
# generator tests and by the generated-config validation check.
{
  hideDesktopWidgets = true;
  disableMinimize = false;
  audioBeatThreshold = 2.5;
  configNotificationDisableFailed = true;
  layout = {
    gaps = 8;
    defaultColumnWidth = { proportion = 0.5; };
    focusRing = { on = true; width = 2; };
    tabIndicator = {
      activeColor = "#ffffff";
      activeGradient = {
        from = "#ffffff";
        to = "#000000";
        angle = 90;
        relativeTo = "window";
        "in" = "oklab";
      };
      length = { totalProportion = 0.4; };
    };
    insertHint = {
      on = true;
      color = "accent";
      gradient = { from = "#111111"; to = "#222222"; };
    };
  };
  input = {
    warpMouseToFocus = false;
    warpMouseMode = "center-xy";
  };
  gestures = {
    hotCorners = { enabled = false; topLeft = true; };
    touchpad = { enabled = true; naturalSwipe = true; };
    touchscreen = { longPressToMove = true; longPressMs = 300; };
  };
  animations = {
    enabled = false;
    windowOpen = { kind = "spring"; dampingRatio = 0.8; stiffness = 900; epsilon = 0.0001; };
  };
  windowRules = [
    {
      match = [{ appId = "firefox"; }];
      openFloating = true;
      defaultColumnWidth = { fixed = 640; };
      defaultFloatingPosition = { x = 10; y = 20; relativeTo = "top-left"; };
      geometryCornerRadius = { topLeft = 2; topRight = 3; bottomRight = 4; bottomLeft = 5; };
      focusRing = { on = false; };
    }
  ];
  binds = [
    {
      trigger = "Mod+Return";
      hotkeyOverlayHidden = true;
      action = { name = "focus-column-right"; args = [ ]; };
    }
  ];
  borderStyles."Nix-Style".layers = [{ kind = "gradient"; colors = ["red" "blue"]; angle = 90; }];
  outputs."HDMI-A-1".hotCorners = { enabled = false; topLeft = true; };
  taskbar = {
    iconSize = 48;
    showApps = false;
    launchers = [ ];
  };
}
