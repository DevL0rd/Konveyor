# Evaluation test for the declarative settings schema and operation generator.
# Run with:
#   nix-instantiate --eval --strict --arg lib '(import <nixpkgs/lib>)' tests/nix/settings.nix
{ lib, ... }:
let
  schema = import ../../modules/common/settings.nix { inherit lib; };

  evalSettings = settings:
    (lib.evalModules {
      modules = [
        {
          options.programs.konveyor.settings = lib.mkOption {
            type = lib.types.submodule { options = schema.settingsOptions; };
            default = { };
          };
        }
        { programs.konveyor.settings = settings; }
      ];
    }).config.programs.konveyor.settings;

  ops = schema.toOperations (import ./settings-example.nix);

  contains = value: lib.any (item: item == value) ops.config;
  findOp = predicate: lib.head (lib.filter predicate ops.config);

  configNotificationOp = findOp (op: op.op == "setFlag" && op.path == "config-notification/disable-failed");
  activeGradientOp = findOp (op: op.op == "setNode" && op.path == "layout/tab-indicator/active-gradient");
  insertGradientOp = findOp (op: op.op == "setNode" && op.path == "layout/insert-hint/gradient");
  lengthOp = findOp (op: op.op == "setNode" && op.path == "layout/tab-indicator/length");
  hotCornersOp = findOp (op: op.op == "setNode" && op.path == "gestures/hot-corners");
  ruleOp = findOp (op: op.op == "setCollection" && op.name == "window-rule");
  rule = lib.head ruleOp.nodes;
  outputOp = findOp (op: op.op == "setCollection" && op.name == "output");
  output = lib.head outputOp.nodes;
  bindOp = findOp (op: op.op == "setCollection" && op.parent == "binds" && op.name == "*");
  bind = lib.head bindOp.nodes;

  topLevelNodes = lib.unique (lib.concatMap
    (line:
      let match = builtins.match "([a-z][a-z-]*)([ {].*)?" line; in
      if match == null then [ ] else [ (builtins.head match) ])
    (lib.splitString "\n" (builtins.readFile ../../data/default-config.kdl)));
  optionNodes = map schema.camelToKebab (builtins.attrNames schema.settingsOptions);
  unmanagedNodes = lib.filter (node: !(lib.elem node optionNodes) && !(lib.elem (node + "s") optionNodes)) topLevelNodes;

  evaluated = evalSettings {
    layout.gaps = 8;
    borderStyles.Nix.layers = [{ kind = "gradient"; colors = ["red"]; }];
    taskbar.iconSize = 48;
  };
in
assert unmanagedNodes == [ ];
assert lib.generators.toJSON { } (schema.toOperations { }) == "{\"config\":[],\"taskbar\":{}}";
assert contains { op = "setFlag"; path = "hide-desktop-widgets"; enabled = true; };
assert contains { op = "setFlag"; path = "disable-minimize"; enabled = false; };
assert contains { op = "setValue"; path = "audio-beat-threshold"; args = [ 2.5 ]; props = { }; };
assert contains { op = "setValue"; path = "layout/gaps"; args = [ 8 ]; props = { }; };
assert configNotificationOp.enabled == true;
assert contains {
  op = "setNode";
  path = "layout/default-column-width";
  node = { name = "default-column-width"; args = [ ]; props = { }; children = [{ name = "proportion"; args = [ 0.5 ]; props = { }; }]; };
};
assert contains { op = "setToggle"; path = "layout/focus-ring"; enabled = true; };
assert contains {
  op = "setValue";
  path = "layout/tab-indicator/active-color";
  args = [ "#ffffff" ];
  props = { };
};
assert activeGradientOp.node == {
  name = "active-gradient";
  args = [ ];
  props = {
    from = "#ffffff";
    to = "#000000";
    angle = 90;
    "relative-to" = "window";
    "in" = "oklab";
  };
};
assert insertGradientOp.node == {
  name = "gradient";
  args = [ ];
  props = { from = "#111111"; to = "#222222"; };
};
assert lengthOp.node == {
  name = "length";
  args = [ ];
  props = { "total-proportion" = 0.4; };
};
assert hotCornersOp.node.children == [
  { name = "off"; args = [ ]; props = { }; }
  { name = "top-left"; args = [ ]; props = { }; }
];
assert contains { op = "setFlag"; path = "input/warp-mouse-to-focus"; enabled = false; };
assert contains { op = "setFlag"; path = "animations/off"; enabled = true; };
assert lib.any (child: child == {
  name = "focus-ring";
  args = [ ];
  props = { };
  children = [{ name = "off"; args = [ ]; props = { }; }];
}) rule.children;
assert lib.any (child: child == {
  name = "default-column-width";
  args = [ ];
  props = { };
  children = [{ name = "fixed"; args = [ 640 ]; props = { }; }];
}) rule.children;
assert lib.any (child: child == {
  name = "default-floating-position";
  args = [ ];
  props = { x = 10; y = 20; "relative-to" = "top-left"; };
}) rule.children;
assert lib.any (child: child == {
  name = "geometry-corner-radius";
  args = [ 2 3 4 5 ];
  props = { };
}) rule.children;
assert lib.any (child: child.name == "hot-corners"
  && child.children == [
    { name = "off"; args = [ ]; props = { }; }
    { name = "top-left"; args = [ ]; props = { }; }
  ]) output.children;
assert bind.props."hotkey-overlay-title" == null;
assert ops.taskbar == { iconSize = 48; showApps = false; launchers = [ ]; };
assert evaluated.layout.gaps == 8;
assert !(builtins.tryEval (evalSettings { gestures.touchpad.longPressToMove = true; }).gestures.touchpad.longPressToMove).success;
assert (evalSettings { gestures.touchscreen.longPressToMove = true; }).gestures.touchscreen.longPressToMove == true;
assert !(builtins.tryEval (evalSettings { layout.focusRing.activeGradient = { to = "#000000"; }; }).layout.focusRing.activeGradient.from).success;
assert !(builtins.tryEval (builtins.deepSeq (schema.toOperations {
  animations.windowOpen = { kind = "spring"; dampingRatio = 0.8; };
}).config true)).success;
assert !(builtins.tryEval (builtins.deepSeq (schema.toOperations {
  animations.windowOpen = { curve = "cubic-bezier"; bezier = [ 0.2 0.8 ]; };
}).config true)).success;
true
