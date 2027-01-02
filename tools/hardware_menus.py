"""Operator-facing command allowlists. Only live menus can write to UART."""

from dataclasses import dataclass
import re


@dataclass(frozen=True)
class Menu:
    name: str
    context: str
    commands: dict[str, str]
    prefix: str | None = None  # None reserves a future menu without a driver.


MENUS = {
    "1": Menu("Stepper Motor",
              "Operator-confirmed unloaded bench tests: bounded and continuous rotation passed.\n"
              "No live detection or electrical, thermal, mechanical or safety qualification.\n"
              "CW/CCW are nominal. HOLD energizes coils and is never a brake.", {
        "CW": "Rotate clockwise continuously (nominal)",
        "CCW": "Rotate counterclockwise continuously (nominal)",
        "FAST": "Increase speed by shortening the interval 250 us",
        "SLOW": "Decrease speed by lengthening the interval 250 us",
        "NORMAL": "Reset continuous interval to 1500 us",
        "STOP": "Stop and request all outputs low",
        "HOLD": "Stop progression with current phase energized",
        "START": "Resume continuous rotation in last selected direction",
        "STATUS": "Show state, phase count, interval and estimated RPM",
        "RELEASE": "Request all low and clear fault after inspection",
        "STEP FWD|REV count [us]": "Bounded sequence, e.g. STEP FWD 8 10000",
    }, "STEPPER "),
    "2": Menu("Servo Motor", "SG90 bench only. GPIO4, 50 Hz, 14 bits. Operator-confirmed movement. No live detection or door feedback. Calibration deferred to assembly.", {
        "INIT": "Prepare timer without sending a pulse",
        "OPEN": "Target +90 degrees from CENTER (default 2000 us)", "CLOSE": "Target -90 degrees from CENTER (default 1000 us)",
        "CENTER": "Reference position (default 1500 us)", "TOGGLE": "CLOSE to OPEN, otherwise CLOSE",
        "STATUS": "Last command only, door position unknown", "RELEASE": "Release PWM",
        "STOP": "Release PWM, no mechanical brake",
    }, "SERVO "),
    "3": Menu("LCD Display", "LCD1602 isolated patterns verified. Inspect actual text visually.", {
        "PROBE": "Check ACK at 0x27", "INIT": "Initialize the LCD",
        "TEST": "Alternate test patterns", "LINE1 text": "1-16 ASCII characters, e.g. LINE1 Lift A",
        "LINE2 text": "Write lower row, e.g. LINE2 Floor -1",
        "CLEAR": "Clear both rows", "BACKLIGHT ON": "Request light on",
        "BACKLIGHT OFF": "Request light off", "STATUS": "Driver and last light command",
        "DEINIT": "Release LCD resources before stepper use",
    }, "LCD "),
    "4": Menu("Distance Sensor", "VL53L0X temporarily unavailable during soldering. Driver pending.", {
        "PROBE": "Check 0x29", "INIT": "Prepare continuous ranging",
        "READ": "Read mm and cm or report timeout/out of range",
        "START": "Start monitoring", "STOP": "Stop monitoring",
        "INTERVAL ms": "Reporting period, e.g. INTERVAL 1000 (default)",
        "LCD ON": "Enable independent LCD refresh", "LCD OFF": "Disable LCD refresh",
        "STATUS": "Acquisition and reporting state", "DEINIT": "Release sensor",
    }),
    "5": Menu("Magnetic Sensor", "Optional reed contact. Driver not implemented.", {
        "READ": "Read GPIO11 active-low contact", "START": "Monitor changes",
        "STOP": "Stop monitoring", "STATUS": "Show input state",
    }),
    "6": Menu("Weight Sensor", "HX711 and load cell unavailable. Driver pending.", {
        "PROBE": "Check converter readiness", "INIT": "Prepare ADC", "READ": "Read sample",
        "TARE": "Set zero", "CALIBRATE": "Use known reference",
        "START": "Monitor readings", "STOP": "Stop readings",
        "STATUS": "Show calibration state", "DEINIT": "Release converter",
    }),
    "7": Menu("Seven Segment Display", "5161AS available (owner), untested. Wiring, pin mapping and resistors unverified. Driver not implemented.", {
        "INIT": "Prepare segments", "DISPLAY digit": "Show one digit, e.g. DISPLAY 5",
        "TEST": "Test segments", "CLEAR": "Blank display",
        "STATUS": "Show last command", "DEINIT": "Release pins",
    }),
    "8": Menu("System Diagnostics", "Native UART console. Elevator motion remains denied.", {
        "PING": "Check link", "VERSION": "Firmware and SDK", "SYSTEM STATUS": "Mode and authorization",
        "SYSTEM INFO": "Platform details", "MEMORY": "Heap and terminal stack", "UPTIME": "Microseconds",
        "COMPONENTS": "Inventory and state", "GPIO MAP": "Reserved pins",
    }, ""),
}


def describe(key):
    if not key:
        items = "\n".join(f"[{k}] {m.name}" for k, m in MENUS.items())
        return f"===== SMART ELEVATOR HARDWARE CONTROL CENTER =====\n{items}\n[0] Exit"
    menu = MENUS[key]
    title = "MOTOR CONTROLLER" if key == "1" else menu.name.upper()
    items = "\n".join(f"{cmd:<15} - {desc}" for cmd, desc in menu.commands.items())
    return f"===== {title} =====\n{menu.context}\n{items}\nHELP - Show commands | BACK - Main menu | EXIT - Close"


def translate(key, raw):
    menu = MENUS[key]
    if menu.prefix is None:
        raise ValueError(menu.context)
    if not raw.isascii() or not raw.isprintable():
        raise ValueError("Use printable ASCII only.")
    if key == "3":
        line = re.fullmatch(r" *(LINE[12]) (.{1,16})", raw, re.I)
        if line:
            return "LCD " + line[1].upper() + " " + line[2]
    cmd = " ".join(raw.upper().split())
    if key == "1":
        step = re.fullmatch(r"STEP (FWD|REV) ([0-9]{1,5})(?: ([0-9]{1,5}))?", cmd)
        if step:
            interval = int(step[3] or 1500)
            if 1 <= int(step[2]) <= 256 and 1000 <= interval <= 10000 and interval % 250 == 0:
                return menu.prefix + cmd
    if cmd in menu.commands:
        return menu.prefix + cmd
    raise ValueError("Invalid command or arguments. Type HELP for examples.")
