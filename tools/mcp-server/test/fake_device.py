# A scripted device on a pseudo-terminal. Prints the slave path, which stands
# in for the device's serial port, then takes JSON commands, one per line, on
# stdin:
#   {"send": [lines], "delay_ms": n}             writes lines after n ms
#   {"on": "DN", "send": [lines], "delay_ms": n}  writes them each time that
#                                                 press code arrives
# Each "6BUI: <code>" line the device receives is printed as "got <code>".
import json
import os
import select
import sys
import threading
import time
import tty

master, slave = os.openpty()
tty.setraw(slave)
print(os.ttyname(slave), flush=True)
# The server opens the slave itself, and won't use a port another process
# holds.
os.close(slave)
# Non-blocking: select() reports the master readable while no process has
# the slave open, and a blocking read begun as the server opens it would
# hold up stdin commands until the device next receives something.
os.set_blocking(master, False)

replies = {}
lock = threading.Lock()


def send_later(lines, delay_ms):
    def write():
        with lock:
            for line in lines:
                os.write(master, (line + "\n").encode())
    threading.Timer(delay_ms / 1000.0, write).start()


# stdin is read unbuffered: a buffered readline() can take several commands
# off the pipe and return one, leaving the rest where select() can't see them.
stdin = sys.stdin.fileno()
commands = b""
received = b""
while True:
    ready, _, _ = select.select([stdin, master], [], [])
    if stdin in ready:
        chunk = os.read(stdin, 4096)
        if not chunk:
            break
        commands += chunk
        while b"\n" in commands:
            line, commands = commands.split(b"\n", 1)
            command = json.loads(line)
            if "on" in command:
                replies[command["on"]] = command
            else:
                send_later(command["send"], command.get("delay_ms", 0))
    if master in ready:
        try:
            received += os.read(master, 1024)
        except BlockingIOError:
            continue
        except OSError:
            # No process has the slave open
            time.sleep(0.01)
            continue
        while b"\n" in received:
            raw, received = received.split(b"\n", 1)
            text = raw.decode(errors="replace").strip()
            if text.startswith("6BUI: "):
                code = text[len("6BUI: "):]
                print("got " + code, flush=True)
                reply = replies.get(code)
                if reply:
                    send_later(reply["send"], reply.get("delay_ms", 0))
