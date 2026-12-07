// Teaching rule: log real press counter changes and update button color.
// MQTT restore / first publish must NOT look like a physical press.

var lastPressCounter1 = null;

defineRule("panel_button1_press", {
  whenChanged: "modbus:17:panel/press_counter_1",
  then: function (newValue) {
    var prev = lastPressCounter1;
    lastPressCounter1 = newValue;
    if (prev === null) {
      return;
    }
    if (newValue === prev) {
      return;
    }
    log("panel press_counter_1: " + prev + " -> " + newValue);
    var color = (parseInt(newValue, 10) || 0) % 8;
    dev["modbus:17:panel"]["color_1"] = color;
  },
});