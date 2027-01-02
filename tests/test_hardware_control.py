"""Host tests. No serial port, SDK or physical components required."""

from pathlib import Path
import queue
import sys
import threading
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from hardware_control import Link, run
from hardware_menus import MENUS, describe, translate


class Port:
    def __init__(self):
        self.rx = queue.Queue()
        self.writes = []
        self.closed = False

    def write(self, data):
        self.writes.append(data.decode().rstrip("\n"))
        return len(data)

    def read(self, size):
        try:
            data = self.rx.get(timeout=0.01)
        except queue.Empty:
            return b""
        if data is None:
            raise OSError("cable removed")
        return data

    def close(self):
        self.closed = True


class ConsoleTests(unittest.TestCase):
    def setUp(self):
        self.port = Port()
        self.lines = []
        self.now = 0
        self.link = Link(self.port, self.lines.append, lambda: self.now)
        self.addCleanup(self.link.close)

    def test_stepper_evidence_label(self):
        menu = describe("1")
        self.assertIn("Operator-confirmed unloaded bench tests", menu)
        self.assertIn("continuous rotation passed", menu)
        self.assertIn("No live detection", menu)
        self.assertNotIn("awaits physical validation", menu)

    def test_translation(self):
        for cmd in "CW CCW FAST SLOW NORMAL STOP HOLD START STATUS RELEASE".split():
            self.assertEqual(translate("1", cmd.lower()), "STEPPER " + cmd)
        self.assertEqual(translate("1", "step rev 256 1000"), "STEPPER STEP REV 256 1000")
        for cmd in ("STEP FWD 257", "STEP REV 0", "STEP REV 5 1700", "RENEW", "CW\nSTART"):
            with self.assertRaises(ValueError):
                translate("1", cmd)
        for cmd in MENUS["8"].commands:
            self.assertEqual(translate("8", cmd.lower()), cmd)

    def test_servo_evidence_label(self):
        menu = describe("2")
        self.assertIn("Operator-confirmed movement", menu)
        self.assertIn("No live detection or door feedback", menu)
        self.assertIn("Calibration deferred to assembly", menu)

    def test_servo(self):
        for cmd in "INIT OPEN CLOSE CENTER TOGGLE STATUS RELEASE STOP".split():
            self.assertEqual(translate("2", cmd.lower()), "SERVO " + cmd)
        for cmd in ("OPEN 1", "PWM 1000", "RENEW", "TOGGLE\nOPEN"):
            with self.assertRaises(ValueError):
                translate("2", cmd)

    def test_servo_ack_and_timeout(self):
        link = self.link
        ack = "OK servo commanded 1500 us, door position unknown"
        link.received(ack)
        link.send("SERVO INIT")
        link.received("OK servo ready, no pulse")
        self.now = 1
        link.heartbeat()
        self.assertEqual(self.port.writes, ["SERVO INIT"])
        link.send("SERVO CENTER")
        link.received(ack)
        self.now = 1.5
        link.heartbeat()
        link.received("OK servo renewed")
        self.now = 2
        link.heartbeat()
        self.assertEqual(self.port.writes.count("SERVO RENEW"), 2)
        self.now = 3
        link.heartbeat()
        link.received(ack)
        self.now = 4
        link.heartbeat()
        self.assertEqual(self.port.writes[-1], "SERVO RELEASE")

    def test_servo_cannot_resume_from_stale_input(self):
        ack = "OK servo commanded 2000 us, door position unknown"
        for reason in ("SERVO expired, PWM released", "ERROR servo command failed",
                       "Component Diagnostics ready. Send HELP."):
            self.link.send("SERVO OPEN")
            self.link.received(ack)
            self.link.received(reason)
            self.link.received(ack)
            self.now += 1
            self.link.heartbeat()
        self.link.send("SERVO TOGGLE")
        self.link.send("SERVO STOP")
        self.link.received(ack)
        self.now += 1
        self.link.heartbeat()
        self.link.disconnected("lost")
        self.assertFalse(self.link.send("SERVO CENTER"))
        self.assertNotIn("SERVO RENEW", self.port.writes)
        self.assertEqual(self.port.writes[-1], "SERVO STOP")

    def test_servo_release_on_exit(self):
        for exit_cmd in ("exit", KeyboardInterrupt()):
            port = Port()
            inputs = iter(["2", "help", "init", "open", exit_cmd])
            def read(_):
                value = next(inputs)
                if isinstance(value, KeyboardInterrupt):
                    raise value
                return value
            run("mock", 115200, lambda *_: port, read, self.lines.append)
            self.assertEqual(port.writes, ["SERVO INIT", "SERVO OPEN", "SERVO RELEASE"])
            self.assertTrue(port.closed)

    def test_lcd(self):
        self.assertEqual(translate("3", "line1  Lift a "), "LCD LINE1  Lift a ")
        self.assertEqual(translate("3", "Line2 1234567890ABCDEF"), "LCD LINE2 1234567890ABCDEF")
        for cmd in ("LINE2", "LINE1 " + "x"*17, "LINE1 A\rCW", "LINE1 \x00", "LINE1 \u00e9"):
            with self.assertRaises(ValueError):
                translate("3", cmd)
        self.assertEqual(translate("3", "bAckLight off"), "LCD BACKLIGHT OFF")

    def test_future_components(self):
        self.assertIn("5161AS available (owner), untested", describe("7"))
        for key in "4567":
            self.assertIn("HELP", describe(key))
            for cmd in MENUS[key].commands:
                with self.assertRaises(ValueError):
                    translate(key, cmd)

    def test_ack_deadline_and_no_replay(self):
        link = self.link
        link.received("STEPPER running | continuous CCW")
        link.heartbeat()
        self.assertFalse(self.port.writes)
        link.send("STEPPER CW")
        link.received("STEPPER running | continuous CW")
        self.now = 0.5
        link.heartbeat()
        self.assertEqual(self.port.writes[-1], "STEPPER RENEW")
        link.received("OK lease renewed")
        link.send("STEPPER HOLD")
        self.now = 1
        link.heartbeat()
        self.assertEqual(self.port.writes.count("STEPPER RENEW"), 2)
        self.now = 1.9
        link.heartbeat()
        self.assertEqual(self.port.writes[-2:], ["STEPPER STOP", "STEPPER RELEASE"])
        link.received("OK lease renewed")
        self.now = 5
        link.heartbeat()
        self.assertEqual(self.port.writes[-1], "STEPPER RELEASE")

    def test_no_renewal_after_stop_or_rejection(self):
        self.link.send("STEPPER CW")
        self.link.received("ERROR incompatible state or no active phase")
        self.link.received("STEPPER running | continuous CW")
        self.now = 4
        self.link.heartbeat()
        self.link.send("STEPPER CCW")
        self.link.send("STEPPER STOP")
        self.link.received("STEPPER running | continuous CCW")
        self.now = 8
        self.link.heartbeat()
        self.assertNotIn("STEPPER RENEW", self.port.writes)

    def test_background_receive_and_disconnect(self):
        seen = threading.Event()
        self.link.show = lambda text: seen.set() if "PONG" in text else None
        self.link.start()
        self.port.rx.put(b"PO")
        self.link.send("PING")
        self.port.rx.put(b"NG\r\n")
        self.assertTrue(seen.wait(1))
        self.link.send("STEPPER CW")
        self.port.rx.put(None)
        self.assertTrue(self.link.closed.wait(1))
        self.assertFalse(self.link.send("STEPPER START"))
        self.assertEqual(self.port.writes, ["PING", "STEPPER CW"])

    def test_manual_reconnect(self):
        other = Port()
        ports = iter([self.port, other])
        def commands():
            yield "1"
            yield "CW"
            self.port.rx.put(None)
            for _ in range(100):
                if any("cable removed" in s for s in self.lines):
                    break
                time.sleep(.01)
            yield "START"
            yield "reconnect"
            yield "8"
            yield "ping"
            yield "exit"
        inputs = commands()
        run("mock", 115200, lambda *_: next(ports), lambda _: next(inputs), self.lines.append)
        self.assertEqual(other.writes, ["PING", "STEPPER STOP", "STEPPER RELEASE"])
        self.assertTrue(self.port.closed and other.closed)

    def test_back_and_interrupt(self):
        def commands():
            self.assertFalse(self.port.writes)
            yield "1"
            yield "CW"
            yield "BACK"
            yield "2"
            yield "open"
            yield "back"
            yield "1"
            yield "CCW"
            raise KeyboardInterrupt
        inputs = commands()
        run("mock", 115200, lambda *_: self.port, lambda _: next(inputs), self.lines.append)
        self.assertEqual(self.port.writes, ["STEPPER CW", "STEPPER STOP", "STEPPER RELEASE",
                                            "SERVO OPEN", "SERVO RELEASE",
                                            "STEPPER CCW", "STEPPER STOP", "STEPPER RELEASE"])
        self.assertTrue(self.port.closed)


if __name__ == "__main__":
    unittest.main()
