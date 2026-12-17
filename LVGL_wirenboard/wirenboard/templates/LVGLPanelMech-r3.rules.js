// ============================================================================
// LVGLPanelMech-r3.rules.js
// OOP wrapper + demo PLC for LVGL Panel Mech Winch -r3
// Wiren Board wb-rules 2.0 / ECMAScript 5 (Duktape)
//
// Device template ID in JSON: lvgl-panel-mech-winch
// Device instance ID used by this rules file: lvgl-panel-mech-winch_17
// Change PANEL_DEVICE_ID if the actual MQTT device ID is different.
//
// IMPORTANT:
// - This file controls panel registers (button enable/color, LED indication,
//   status line). It does NOT drive physical motors or power contactors.
// - led_state_*_lim_* and led_state_pwr* are Holding controls used as panel
//   indication/command registers in this map; they are not physical feedback.
// - A press is detected by an increase of press_counter_*.
// - The first observed counter value is synchronization only, not a press.
// - Counter decreases/resets are ignored as presses. Counter wraparound is
//   treated as a reset because the counter width/rollover semantics are not
//   specified in the supplied JSON.
// ============================================================================


// ============================================================================
// CONFIGURATION / ALIASES
// ============================================================================

var PANEL_DEVICE_ID = "lvgl-panel-mech-winch_17";

var PANEL_MOTOR_IDS = [
  "L1", "L2", "L3", "L4", "L5", "L6",
  "L7", "L8", "S1", "S2", "S3"
];

var PANEL_POWER_IDS = [1, 2, 3, 4, 5];

// Color values are palette indexes 0..7 in the supplied device map.
// This demo uses 0 as inactive and 1 as active.
var PANEL_COLOR_INACTIVE = 0;
var PANEL_COLOR_ACTIVE = 1;


// ============================================================================
// INTERNAL HELPERS
// ============================================================================

function panelDefineProperty(object, name, getter, setter) {
  var descriptor = {
    enumerable: true,
    configurable: false,
    get: getter
  };

  if (typeof setter === "function") {
    descriptor.set = setter;
  }

  Object.defineProperty(object, name, descriptor);
}


function panelRuleName(deviceId, controlName) {
  return "lvgl_" + (deviceId + "_" + controlName)
    .replace(/[^a-zA-Z0-9_]/g, "_");
}


// ============================================================================
// ROOT DEVICE OBJECT
// ============================================================================

function LVGLPanelMech(deviceId) {
  if (!deviceId) {
    throw new Error("LVGLPanelMech: deviceId is required");
  }

  this.deviceId = deviceId;
  this.motors = {};
  this.power = {};

  this.diagnostics = new LVGLPanelDiagnostics(this);
  this.status = new LVGLPanelStatus(this);

  var i;
  var motorId;
  var powerId;

  for (i = 0; i < PANEL_MOTOR_IDS.length; i++) {
    motorId = PANEL_MOTOR_IDS[i];
    this.motors[motorId] = new LVGLMotor(this, motorId);
  }

  for (i = 0; i < PANEL_POWER_IDS.length; i++) {
    powerId = PANEL_POWER_IDS[i];
    this.power[powerId] = new LVGLPowerBlock(this, powerId);
  }
}


// Low-level read by control name.
LVGLPanelMech.prototype.read = function (controlName) {
  try {
    return dev[this.deviceId][controlName];
  } catch (error) {
    log("LVGL READ ERROR " + this.deviceId + "/" + controlName + ": " + error);
    return undefined;
  }
};


// Low-level write by control name.
LVGLPanelMech.prototype.write = function (controlName, value) {
  try {
    dev[this.deviceId][controlName] = value;
    return true;
  } catch (error) {
    log("LVGL WRITE ERROR " + this.deviceId + "/" + controlName + ": " + error);
    return false;
  }
};


LVGLPanelMech.prototype.readNumber = function (controlName) {
  var value = this.read(controlName);

  if (value === undefined || value === null || value === "") {
    return null;
  }

  var number = Number(value);
  return isFinite(number) ? number : null;
};


LVGLPanelMech.prototype.readSwitch = function (controlName) {
  var value = this.read(controlName);

  return value === true ||
    value === 1 ||
    value === "1" ||
    value === "true";
};


LVGLPanelMech.prototype.writeSwitch = function (controlName, value) {
  return this.write(controlName, !!value);
};


LVGLPanelMech.prototype.writeColor = function (controlName, value) {
  var color = Number(value);

  if (!isFinite(color) ||
      Math.floor(color) !== color ||
      color < 0 || color > 7) {
    log("LVGL INVALID COLOR " + controlName + " = " + value + " (expected 0..7)");
    return false;
  }

  return this.write(controlName, color);
};


LVGLPanelMech.prototype.writeText = function (controlName, value) {
  return this.write(controlName, String(value));
};


// ============================================================================
// PANEL BUTTON
// ============================================================================

// suffix examples: L1_up, L1_down, pwr1_on, pwr1_off
function LVGLPanelButton(panel, suffix) {
  this.panel = panel;
  this.suffix = suffix;

  this._enabledControl = "enabled_" + suffix;
  this._colorControl = "color_" + suffix;
  this._inputControl = "input_" + suffix;
  this._counterControl = "press_counter_" + suffix;

  this._listeners = [];
  this._ruleRegistered = false;

  // If retained/current value is already available, use it as baseline.
  // If not, the first value delivered to whenChanged becomes the baseline.
  this._lastCounter = panel.readNumber(this._counterControl);

  var self = this;

  panelDefineProperty(this, "enabled",
    function () {
      return self.panel.readSwitch(self._enabledControl);
    },
    function (value) {
      self.panel.writeSwitch(self._enabledControl, value);
    }
  );

  panelDefineProperty(this, "color",
    function () {
      return self.panel.readNumber(self._colorControl);
    },
    function (value) {
      self.panel.writeColor(self._colorControl, value);
    }
  );

  // Read-only discrete input state from input_*.
  panelDefineProperty(this, "input",
    function () {
      return self.panel.readSwitch(self._inputControl);
    }
  );

  // Read-only press counter value.
  panelDefineProperty(this, "pressCount",
    function () {
      return self.panel.readNumber(self._counterControl);
    }
  );
}


LVGLPanelButton.prototype.setColor = function (value) {
  this.color = value;
  return this;
};


LVGLPanelButton.prototype.setEnabled = function (value) {
  this.enabled = value;
  return this;
};


// Register a callback for counter increments.
// Callback signature: callback(count, currentCounter, previousCounter).
LVGLPanelButton.prototype.onPress = function (callback) {
  if (typeof callback !== "function") {
    log("LVGL onPress: callback must be a function for " + this.suffix);
    return this;
  }

  this._listeners.push(callback);

  // Only one wb-rules rule is created per button, even if multiple
  // application callbacks subscribe to this button.
  if (this._ruleRegistered) {
    return this;
  }

  this._ruleRegistered = true;

  var self = this;

  defineRule(panelRuleName(this.panel.deviceId, this._counterControl), {
    whenChanged: this.panel.deviceId + "/" + this._counterControl,

    then: function (newValue) {
      if (newValue === undefined || newValue === null || newValue === "") {
        return;
      }

      var current = Number(newValue);

      if (!isFinite(current) || Math.floor(current) !== current) {
        return;
      }

      // Initial retained publish / first observation: synchronization only.
      if (self._lastCounter === null) {
        self._lastCounter = current;
        log("LVGL COUNTER INIT " + self.suffix + " = " + current);
        return;
      }

      var previous = self._lastCounter;
      self._lastCounter = current;

      // Unchanged value: no event.
      if (current === previous) {
        return;
      }

      // Counter reset or rollover: update baseline, do not synthesize presses.
      if (current < previous) {
        log("LVGL COUNTER RESET " + self.suffix + ": " + previous + " -> " + current);
        return;
      }

      var count = current - previous;

      log("LVGL PRESS " + self.suffix + " x" + count);

      var i;
      for (i = 0; i < self._listeners.length; i++) {
        try {
          self._listeners[i](count, current, previous);
        } catch (error) {
          log("LVGL PRESS HANDLER ERROR " + self.suffix + ": " + error);
        }
      }
    }
  });

  return this;
};


// ============================================================================
// PANEL LED INDICATOR
// ============================================================================

// These are Holding controls used to command panel indication.
// They are not physical sensor feedback.
function LVGLPanelIndicator(panel, stateControl, colorControl) {
  this.panel = panel;
  this._stateControl = stateControl;
  this._colorControl = colorControl;

  var self = this;

  panelDefineProperty(this, "state",
    function () {
      return self.panel.readSwitch(self._stateControl);
    },
    function (value) {
      self.panel.writeSwitch(self._stateControl, value);
    }
  );

  panelDefineProperty(this, "color",
    function () {
      return self.panel.readNumber(self._colorControl);
    },
    function (value) {
      self.panel.writeColor(self._colorControl, value);
    }
  );
}


// ============================================================================
// MOTOR UI OBJECT
// ============================================================================

function LVGLMotor(panel, id) {
  this.panel = panel;
  this.id = id;

  this.up = new LVGLPanelButton(panel, id + "_up");
  this.down = new LVGLPanelButton(panel, id + "_down");

  // LED indication outputs for upper/lower limit switches.
  // The JSON defines these as Holding registers, not physical inputs.
  this.limitUpLed = new LVGLPanelIndicator(
    panel,
    "led_state_" + id + "_lim_up",
    "led_color_" + id + "_lim_up"
  );

  this.limitDownLed = new LVGLPanelIndicator(
    panel,
    "led_state_" + id + "_lim_down",
    "led_color_" + id + "_lim_down"
  );

  // Cached UI command state, initialized from the current button colors.
  // This is not measured motor direction or motion feedback.
  this._direction = null;

  var upColor = this.up.color;
  var downColor = this.down.color;

  var upActive = upColor !== null && upColor !== PANEL_COLOR_INACTIVE;
  var downActive = downColor !== null && downColor !== PANEL_COLOR_INACTIVE;

  if (upActive && !downActive) {
    this._direction = "up";
  } else if (downActive && !upActive) {
    this._direction = "down";
  } else if (upActive && downActive) {
    log("LVGL WARNING: both direction colors active for " + id);
  }

  var self = this;

  panelDefineProperty(this, "direction",
    function () {
      return self._direction || "stop";
    },
    function (value) {
      self.setDirection(value);
    }
  );
}


LVGLMotor.prototype.setDirection = function (direction) {
  if (direction !== "up" &&
      direction !== "down" &&
      direction !== "stop" &&
      direction !== null) {
    log("LVGL INVALID DIRECTION for " + this.id + ": " + direction);
    return false;
  }

  this._direction = (direction === "stop" || direction === null)
    ? null
    : direction;

  // UI indication only: active direction gets color 1, other gets color 0.
  this.up.color = this._direction === "up"
    ? PANEL_COLOR_ACTIVE
    : PANEL_COLOR_INACTIVE;

  this.down.color = this._direction === "down"
    ? PANEL_COLOR_ACTIVE
    : PANEL_COLOR_INACTIVE;

  log("MOTOR UI " + this.id + ": " + (this._direction || "STOP"));
  return true;
};


LVGLMotor.prototype.toggleDirection = function (direction, pressCount) {
  var count = Number(pressCount);

  if ((direction !== "up" && direction !== "down") ||
      !isFinite(count) || count < 1) {
    return;
  }

  // Each press toggles. An even number has no net effect.
  if (count % 2 === 0) {
    return;
  }

  if (this._direction === direction) {
    this.setDirection("stop");
  } else {
    this.setDirection(direction);
  }
};


LVGLMotor.prototype.stop = function () {
  this.setDirection("stop");
};


// ============================================================================
// POWER BLOCK UI OBJECT
// ============================================================================

function LVGLPowerBlock(panel, number) {
  this.panel = panel;
  this.number = number;

  var suffix = "pwr" + number;

  this.on = new LVGLPanelButton(panel, suffix + "_on");
  this.off = new LVGLPanelButton(panel, suffix + "_off");

  this.indicator = new LVGLPanelIndicator(
    panel,
    "led_state_" + suffix,
    "led_color_" + suffix
  );

  var self = this;

  // This reads the panel's LED state Holding register, not measured
  // electrical feedback from the power circuit.
  panelDefineProperty(this, "state",
    function () {
      return self.indicator.state;
    },
    function (value) {
      self.setState(value);
    }
  );
}


LVGLPowerBlock.prototype.setState = function (isOn) {
  isOn = !!isOn;

  this.on.color = isOn ? PANEL_COLOR_ACTIVE : PANEL_COLOR_INACTIVE;
  this.off.color = isOn ? PANEL_COLOR_INACTIVE : PANEL_COLOR_ACTIVE;

  this.indicator.state = isOn;
  this.indicator.color = PANEL_COLOR_ACTIVE;

  log("POWER UI BLOCK " + this.number + ": " + (isOn ? "ON" : "OFF"));
};


// ============================================================================
// DIAGNOSTICS OBJECT
// ============================================================================

function LVGLPanelDiagnostics(panel) {
  this.panel = panel;

  var self = this;

  panelDefineProperty(this, "mapVersion",
    function () {
      return self.panel.readNumber("map_version");
    }
  );

  panelDefineProperty(this, "bootId",
    function () {
      return self.panel.readNumber("boot_id");
    }
  );
}


// ============================================================================
// STATUS LINE OBJECT
// ============================================================================

function LVGLPanelStatus(panel) {
  this.panel = panel;

  var self = this;

  panelDefineProperty(this, "color",
    function () {
      return self.panel.readNumber("status_color");
    },
    function (value) {
      self.panel.writeColor("status_color", value);
    }
  );

  panelDefineProperty(this, "text",
    function () {
      return self.panel.read("status_text");
    },
    function (value) {
      self.panel.writeText("status_text", value);
    }
  );
}


// ============================================================================
// DEMO APPLICATION
// ============================================================================

var panel = new LVGLPanelMech(PANEL_DEVICE_ID);


// --------------------------------------------------------------------------
// Diagnostics
// --------------------------------------------------------------------------

log("LVGL PANEL RULES STARTED: " + PANEL_DEVICE_ID);
log("LVGL MAP VERSION: " + panel.diagnostics.mapVersion);
log("LVGL BOOT ID: " + panel.diagnostics.bootId);

if (panel.diagnostics.mapVersion !== null &&
    panel.diagnostics.mapVersion !== 4) {
  log("LVGL WARNING: expected map version 4, got " +
      panel.diagnostics.mapVersion);
}


// --------------------------------------------------------------------------
// Motor button handlers
// --------------------------------------------------------------------------

var motorIndex;

for (motorIndex = 0; motorIndex < PANEL_MOTOR_IDS.length; motorIndex++) {
  (function (motor) {
    // This demo enables the UP/DOWN touch buttons.
    motor.up.enabled = true;
    motor.down.enabled = true;

    motor.up.onPress(function (count) {
      motor.toggleDirection("up", count);
    });

    motor.down.onPress(function (count) {
      motor.toggleDirection("down", count);
    });
  })(panel.motors[PANEL_MOTOR_IDS[motorIndex]]);
}


// --------------------------------------------------------------------------
// Power button handlers
// --------------------------------------------------------------------------

var powerIndex;

for (powerIndex = 0; powerIndex < PANEL_POWER_IDS.length; powerIndex++) {
  (function (block) {
    // This demo enables the ON/OFF touch buttons.
    block.on.enabled = true;
    block.off.enabled = true;

    block.on.onPress(function () {
      block.state = true;
    });

    block.off.onPress(function () {
      block.state = false;
    });
  })(panel.power[PANEL_POWER_IDS[powerIndex]]);
}


// --------------------------------------------------------------------------
// Startup status
// --------------------------------------------------------------------------

panel.status.text = "PLC demo ready";

log("LVGL PANEL DEMO INITIALIZED");
