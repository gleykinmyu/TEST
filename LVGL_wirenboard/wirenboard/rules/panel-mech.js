// Demo PLC for example_mech (map v4, LVGLPanelMech-r3).
// A real press is confirmed by writing Holding Color/State.
// MQTT restore / first publish must NOT look like a physical press.

var DEVICE = "modbus:17:lvgl-panel-mech-winch";

var MOTORS = ["L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "S1", "S2", "S3"];
var POWER = [1, 2, 3, 4, 5];

function colorOf(name) {
  return parseInt(dev[DEVICE][name], 10) || 0;
}

function trackPress(channel, onPress) {
  var last = null;
  defineRule("panel_mech_" + channel, {
    whenChanged: DEVICE + "/" + channel,
    then: function (newValue) {
      var prev = last;
      last = newValue;
      if (prev === null) {
        return;
      }
      if (newValue === prev) {
        return;
      }
      log("panel " + channel + ": " + prev + " -> " + newValue);
      onPress();
    },
  });
}

function bindDirection(motor, dir) {
  var other = dir === "up" ? "down" : "up";
  var colorName = "color_" + motor + "_" + dir;
  var otherColor = "color_" + motor + "_" + other;
  trackPress("press_counter_" + motor + "_" + dir, function () {
    if (colorOf(colorName) !== 0) {
      dev[DEVICE][colorName] = 0;
      return;
    }
    dev[DEVICE][colorName] = 1;
    dev[DEVICE][otherColor] = 0;
  });
}

function bindPower(n, kind) {
  var colorOn = "color_pwr" + n + "_on";
  var colorOff = "color_pwr" + n + "_off";
  var ledState = "led_state_pwr" + n;
  var ledColor = "led_color_pwr" + n;
  trackPress("press_counter_pwr" + n + "_" + kind, function () {
    if (kind === "on") {
      dev[DEVICE][colorOn] = 1;
      dev[DEVICE][colorOff] = 0;
      dev[DEVICE][ledState] = 1;
      dev[DEVICE][ledColor] = 1;
      return;
    }
    dev[DEVICE][colorOff] = 1;
    dev[DEVICE][colorOn] = 0;
    dev[DEVICE][ledState] = 0;
    dev[DEVICE][ledColor] = 1;
  });
}

var mi;
var pi;
for (mi = 0; mi < MOTORS.length; mi++) {
  bindDirection(MOTORS[mi], "up");
  bindDirection(MOTORS[mi], "down");
}
for (pi = 0; pi < POWER.length; pi++) {
  bindPower(POWER[pi], "on");
  bindPower(POWER[pi], "off");
}
