# A scripted device on a pseudo-terminal. Prints the slave path, which stands
# in for the device's serial port, then takes JSON commands, one per line, on
# stdin:
#   {"send": [lines], "delay_ms": n}             writes lines after n ms
#   {"on": "DN", "send": [lines], "delay_ms": n}  writes them each time that
#                                                 press code arrives
#   {"on": "open", ...}                           ...each time the server
#                                                 opens the port, as a board
#                                                 boots when its port opens
# A line in "send" may instead be {"line": text, "after_ms": n}, written n ms
# after the lines before it. Each "6BUI: <code>" line the device receives is
# printed as "got <code>".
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
        for entry in lines:
            if isinstance(entry, dict):
                time.sleep(entry.get("after_ms", 0) / 1000.0)
                entry = entry["line"]
            with lock:
                try:
                    os.write(master, (entry + "\n").encode())
                except OSError:
                    # The server closed the port: the line is lost, as on a
                    # board nothing reads
                    pass
    threading.Timer(delay_ms / 1000.0, write).start()


def reply(trigger):
    command = replies.get(trigger)
    if command:
        send_later(command["send"], command.get("delay_ms", 0))


# stdin is read unbuffered: a buffered readline() can take several commands
# off the pipe and return one, leaving the rest where select() can't see them.
stdin = sys.stdin.fileno()
commands = b""
received = b""
slave_open = False
while True:
    # A timeout, so the slave opening (which makes nothing readable) is seen
    ready, _, _ = select.select([stdin, master], [], [], 0.02)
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
    # With no process holding the slave, reading the master gives b"" or EIO.
    try:
        chunk = os.read(master, 1024)
    except BlockingIOError:
        chunk = None
    except OSError:
        chunk = b""
    was_open, slave_open = slave_open, chunk != b""
    if chunk:
        received += chunk
    elif not slave_open:
        time.sleep(0.01)
    if slave_open and not was_open:
        reply("open")
    while b"\n" in received:
        raw, received = received.split(b"\n", 1)
        text = raw.decode(errors="replace").strip()
        if text.startswith("6BUI: "):
            code = text[len("6BUI: "):]
            print("got " + code, flush=True)
            reply(code)
