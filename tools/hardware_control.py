"""Interactive, unloaded bench diagnostics. Run directly from PowerShell or CMD."""

import argparse
import threading
import time

from hardware_menus import MENUS, describe, translate


def open_uart(port, baud):
    import serial

    device = serial.Serial(port=None, baudrate=baud, timeout=0.05, write_timeout=0.25)
    device.dtr = device.rts = False
    device.port = port
    device.open()
    return device


class Link:
    """One connection per instance. No queue, reconnect replay or startup traffic."""

    def __init__(self, device, show=print, clock=time.monotonic):
        self.device = device
        self.show = show
        self.clock = clock
        self.lock = threading.RLock()
        self.closed = threading.Event()
        self.renew_at = None
        self.reply_due = None
        self.awaiting_start = False
        self.cancel_servo()
        self.worker = threading.Thread(target=self.receive, daemon=True)

    def start(self):
        self.worker.start()

    def write(self, line):
        data = (line + "\n").encode("ascii")
        if self.device.write(data) != len(data):
            raise OSError("Incomplete UART write")

    def cancel_lease(self):
        self.renew_at = self.reply_due = None
        self.awaiting_start = False

    def cancel_servo(self):
        self.servo_pending = False
        self.servo_renew_at = self.servo_reply_due = None

    def send(self, line):
        with self.lock:
            if self.closed.is_set():
                self.show("Disconnected. Command discarded. Use RECONNECT.")
                return False
            try:
                if line in ("STEPPER STOP", "STEPPER RELEASE"):
                    self.cancel_lease()
                if line in ("SERVO STOP", "SERVO RELEASE"):
                    self.cancel_servo()
                self.write(line)
                if line in ("SERVO OPEN", "SERVO CLOSE", "SERVO CENTER", "SERVO TOGGLE"):
                    self.servo_pending = True
                if line in ("STEPPER CW", "STEPPER CCW", "STEPPER START") and self.renew_at is None:
                    self.awaiting_start = True
                return True
            except OSError as exc:
                self.disconnected(exc)
                return False

    def release(self):
        with self.lock:
            self.cancel_lease()
            if self.closed.is_set():
                self.show("Disconnected. Release unconfirmed. Check isolation.")
                return
            for line in ("STEPPER STOP", "STEPPER RELEASE"):
                try:
                    self.write(line)
                except OSError as exc:
                    self.show(f"{line} failed: {exc}")

    def heartbeat(self):
        with self.lock:
            now = self.clock()
            if self.closed.is_set():
                return
            if self.servo_reply_due is not None:
                if now >= self.servo_reply_due:
                    self.send("SERVO RELEASE")
                    self.show("Servo renewal missing. Inspect PWM release before continuing.")
            elif self.servo_renew_at is not None and now >= self.servo_renew_at:
                self.write("SERVO RENEW")
                self.servo_reply_due = now + 0.8
                self.servo_renew_at = now + 0.5
            if self.renew_at is None:
                return
            if self.reply_due is not None:
                if now >= self.reply_due:
                    self.release()
                    self.show("Renewal response missing. Stop and release requested. Inspect before restart.")
            elif now >= self.renew_at:
                self.write("STEPPER RENEW")
                self.reply_due = now + 0.8
                self.renew_at = now + 0.5

    def received(self, line):
        if line == "OK lease renewed":
            with self.lock:
                self.reply_due = None
            return
        with self.lock:
            if line == "OK servo renewed":
                self.servo_reply_due = None
                return
            if self.servo_pending and line.startswith("OK servo commanded "):
                self.servo_pending = False
                self.servo_renew_at = self.clock() + 0.5
            elif line.startswith(("SERVO expired", "OK servo released", "ERROR servo",
                                  "Component Diagnostics ready")):
                self.cancel_servo()
            elif line.startswith("ERROR"):
                self.servo_pending = False
            # Never renew an earlier session just because a status was received.
            if self.awaiting_start and line.startswith("STEPPER running | continuous "):
                self.renew_at = self.clock() + 0.5
                self.awaiting_start = False
            elif line.startswith("ERROR"):
                self.awaiting_start = False
        if line.startswith(("STEPPER expired ", "STEPPER timeout ", "STEPPER fault ",
                            "ERROR stepper fault", "Component Diagnostics ready")):
            with self.lock:
                self.cancel_lease()
        self.show(f"[UART] {line}")

    def receive(self):
        pending = bytearray()
        try:
            while not self.closed.is_set():
                part = self.device.read(256)
                pending.extend(part)
                while b"\n" in pending:
                    line, _, pending = pending.partition(b"\n")
                    self.received(line.decode("ascii", errors="replace").rstrip("\r"))
                if len(pending) > 1024:
                    raise OSError("Unframed UART input")
                self.heartbeat()
        except OSError as exc:
            self.disconnected(exc)

    def disconnected(self, error):
        with self.lock:
            self.cancel_lease()
            self.cancel_servo()
            self.closed.set()
        self.show(f"Disconnected: {error}. No replay. Inspect hardware before RECONNECT.")

    def close(self):
        self.closed.set()
        if self.worker.is_alive():
            self.worker.join(timeout=1)
        self.device.close()


def run(port, baud, connect=open_uart, read=input, show=print):
    key = ""
    link = None
    try:
        reconnect = True
        while True:
            if reconnect:
                reconnect = False
                try:
                    link = Link(connect(port, baud), show)
                    link.start()
                    show(f"Connected to {port} at {baud}. Use PING under System Diagnostics to check firmware.")
                except OSError as exc:
                    show(f"Cannot open {port}: {exc}. Check port and baud or use RECONNECT.")
                show(describe(key))
            live = link and not link.closed.is_set()
            raw = read(("Select component: " if not key else f"{MENUS[key].name}> ")
                       if live else "Disconnected (RECONNECT or EXIT)> ")
            cmd = raw.strip().upper()
            if cmd in ("EXIT", "0"):
                break
            if cmd == "RECONNECT":
                if live:
                    show("Already connected.")
                    continue
                if link:
                    link.close()
                    link = None
                key = ""
                reconnect = True
                continue
            if cmd == "BACK":
                if key == "1" and link:
                    link.release()
                elif key == "2" and link:
                    link.send("SERVO RELEASE")
                key = ""
            elif not key and cmd in MENUS:
                key = cmd
            elif cmd not in ("HELP", ""):
                if not key:
                    show("Select 1-8, HELP, RECONNECT or EXIT.")
                    continue
                try:
                    line = translate(key, raw)
                except ValueError as exc:
                    show(str(exc))
                    continue
                if not link:
                    show("Disconnected. Command discarded.")
                else:
                    link.send(line)
                continue
            show(describe(key))
    except (KeyboardInterrupt, EOFError):
        show("Closing console.")
    finally:
        if link:
            try:
                if key == "2":
                    link.send("SERVO RELEASE")
                else:
                    link.release()
                time.sleep(0.15)
            finally:
                link.close()
        show("Console closed.")


def main():
    parser = argparse.ArgumentParser(description="Smart Elevator isolated hardware diagnostics")
    parser.add_argument("--port", default="COM7")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()
    if not args.port.strip() or args.baud <= 0:
        parser.error("Provide a serial port and positive baud rate.")
    try:
        run(args.port, args.baud)
    except ImportError:
        parser.error("Use the ESP-IDF Python environment with pySerial.")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
