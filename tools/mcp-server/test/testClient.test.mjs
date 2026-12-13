import { test } from "node:test";
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { once } from "node:events";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";
import { SixButtonTestClient } from "../dist/testClient.js";

function screenLine(interactive, { type = "SELECTOR", id = "2", title = "Items", isCancelable = 0 } = {}) {
  return (
    `6BUI->'type=${type};id=${id};title=${title};instr=;interactive=${interactive};footer=;` +
    `cursor=NO_CURSOR;cursorPos=0;hasNext=0;hasPrev=0;isSelected=0;isSelectable=0;isCancelable=${isCancelable}'`
  );
}

// A message the app shows while an action runs, as showMessage() sends it.
const SAVING = screenLine("", { type: "POPUP", id: "none", title: "Saving..." });

function displayLine(text) {
  return `6BUI=>'@0,0;${text}'`;
}

// Starts the scripted device. got holds the press codes it has received.
async function startDevice() {
  const process = spawn("python3", [fileURLToPath(new URL("fake_device.py", import.meta.url))], {
    stdio: ["pipe", "pipe", "inherit"],
  });
  const lines = createInterface({ input: process.stdout });
  const got = [];
  const [path] = await once(lines, "line");
  lines.on("line", (line) => {
    if (line.startsWith("got ")) got.push(line.slice(4));
  });
  const command = (c) => process.stdin.write(JSON.stringify(c) + "\n");
  return {
    path,
    got,
    send: (lines, delayMs = 0) => command({ send: lines, delay_ms: delayMs }),
    on: (code, lines, delayMs = 0) => command({ on: code, send: lines, delay_ms: delayMs }),
    stop: () => process.kill(),
  };
}

async function startClient(device, options = {}) {
  return SixButtonTestClient.start({
    env: {
      SIXBUTTON_SERIAL_PATH: device.path,
      SIXBUTTON_CONNECT_TIMEOUT_MS: "2000",
      SIXBUTTON_DEBUG_LOG: "/dev/null",
    },
    ...options,
  });
}

// Connects, with the device drawing its first screen when the port opens, as
// a board does after the reset that opening its port causes.
async function connectWithBoot(client, device, interactive = "boot") {
  device.on("open", [screenLine(interactive)], 50);
  return client.connect();
}

// Runs body with a connected client, always closing it and the device.
async function withSession(options, body) {
  const device = await startDevice();
  const client = await startClient(device, options);
  try {
    await connectWithBoot(client, device);
    await body(client, device);
  } finally {
    await client.close();
    device.stop();
  }
}

test("connect returns the board's first screen", async () => {
  const device = await startDevice();
  const client = await startClient(device);
  try {
    const screen = await connectWithBoot(client, device);
    assert.equal(screen.interactive, "boot");
  } finally {
    await client.close();
    device.stop();
  }
});

test("press returns the screen the press led to", async () => {
  await withSession({}, async (client, device) => {
    device.on("DN", [screenLine("b")]);
    assert.equal((await client.press("DN")).interactive, "b");
  });
});

test("press returns a screen that arrives late", async () => {
  await withSession({ noRedrawMs: 400 }, async (client, device) => {
    device.on("DN", [screenLine("b")], 300);
    assert.equal((await client.press("DN")).interactive, "b");
  });
});

test("press that redraws nothing returns the current screen", async () => {
  await withSession({ noRedrawMs: 400 }, async (client) => {
    const started = Date.now();
    const screen = await client.press("UP");
    const elapsed = Date.now() - started;
    assert.equal(screen.interactive, "boot");
    assert.ok(elapsed >= 400 && elapsed < 900, `took ${elapsed} ms`);
  });
});

test("press returns the last of a burst", async () => {
  await withSession({}, async (client, device) => {
    device.on("DN", [screenLine("a")]);
    const pressing = client.press("DN");
    device.send([screenLine("b")], 60);
    assert.equal((await pressing).interactive, "b");
  });
});

test("press waits past a transient popup", async () => {
  await withSession({}, async (client, device) => {
    device.on("EN", [SAVING]);
    const pressing = client.press("EN");
    device.send([screenLine("done")], 500);
    assert.equal((await pressing).interactive, "done");
  });
});

test("press returns the display rows that follow its screen", async () => {
  await withSession({}, async (client, device) => {
    device.on("DN", [screenLine("b"), { line: displayLine("b row"), after_ms: 30 }]);
    assert.deepEqual((await client.press("DN")).display, ["b row"]);
  });
});

test("connect returns the display rows of the first screen", async () => {
  const device = await startDevice();
  const client = await startClient(device);
  try {
    device.on("open", [screenLine("boot"), { line: displayLine("boot row"), after_ms: 30 }], 50);
    assert.deepEqual((await client.connect()).display, ["boot row"]);
  } finally {
    await client.close();
    device.stop();
  }
});

test("press waits past a transient popup that follows the first redraw", async () => {
  await withSession({}, async (client, device) => {
    device.on("EN", [screenLine("list"), { line: SAVING, after_ms: 60 },
                     { line: screenLine("done"), after_ms: 1400 }]);
    assert.equal((await client.press("EN")).interactive, "done");
  });
});

test("isTransient decides which popups press waits past", async () => {
  await withSession({ isTransient: () => false }, async (client, device) => {
    device.on("EN", [SAVING]);
    assert.equal((await client.press("EN")).title, "Saving...");
  });
});

test("a transient popup that never ends fails", async () => {
  await withSession({ actionTimeoutMs: 800 }, async (client, device) => {
    device.on("EN", [SAVING]);
    await assert.rejects(client.press("EN"));
  });
});

test("passedScreens keeps a transient popup the press waited past", async () => {
  await withSession({}, async (client, device) => {
    device.on("EN", [SAVING, { line: screenLine("done"), after_ms: 300 }]);
    assert.equal((await client.press("EN")).interactive, "done");
    assert.deepEqual(client.passedScreens().map((s) => s.title), ["Saving..."]);
  });
});

test("passedScreens keeps a short popup", async () => {
  await withSession({}, async (client, device) => {
    device.on("EN", [SAVING, { line: screenLine("done"), after_ms: 40 }]);
    assert.equal((await client.press("EN")).interactive, "done");
    assert.deepEqual(client.passedScreens().map((s) => s.title), ["Saving..."]);
  });
});

test("passedScreens leaves out a screen whose rows followed it", async () => {
  await withSession({}, async (client, device) => {
    device.on("DN", [screenLine("b"), { line: displayLine("b row"), after_ms: 30 }]);
    assert.deepEqual((await client.press("DN")).display, ["b row"]);
    assert.deepEqual(client.passedScreens(), []);
  });
});

test("passedScreens is empty after a press with no redraw", async () => {
  await withSession({ noRedrawMs: 100 }, async (client, device) => {
    device.on("EN", [SAVING, { line: screenLine("done"), after_ms: 300 }]);
    await client.press("EN");
    await client.press("UP");
    assert.deepEqual(client.passedScreens(), []);
  });
});

test("typeText presses the fewest steps per character", async () => {
  await withSession({ noRedrawMs: 30 }, async (client, device) => {
    await client.typeText("aB~");
    const expected = ["DN", "RT", ...Array(28).fill("DN"), "RT", "UP"];
    assert.deepEqual(device.got, expected);
  });
});

test("typeText refuses a character it can't type", async () => {
  await withSession({ noRedrawMs: 30 }, async (client, device) => {
    await assert.rejects(client.typeText("aé"));
    assert.deepEqual(device.got, []);
  });
});

test("long press sends the long code", async () => {
  await withSession({ noRedrawMs: 100 }, async (client, device) => {
    await client.press("DN", true);
    assert.deepEqual(device.got, ["DN-L"]);
  });
});

test("pressUntil stops when done, and fails past maxPresses", async () => {
  await withSession({ noRedrawMs: 100 }, async (client, device) => {
    device.on("DN", [screenLine("x")]);
    const screen = await client.pressUntil("DN", (s) => s.interactive === "x");
    assert.equal(screen.interactive, "x");
    assert.equal(device.got.length, 1);
    await assert.rejects(client.pressUntil("UP", (s) => s.interactive === "never", 3));
    assert.equal(device.got.filter((c) => c === "UP").length, 3);
  });
});

test("restart returns the first screen again", async () => {
  await withSession({}, async (client, device) => {
    device.on("DN", [screenLine("b")]);
    await client.press("DN");
    device.on("open", [screenLine("boot again")], 50);
    assert.equal((await client.restart()).interactive, "boot again");
  });
});

test("close releases the port after a failure", async () => {
  const device = await startDevice();
  await assert.rejects(withSessionOn(device, async () => {
    throw new Error("a test failed");
  }));
  const client = await startClient(device);
  try {
    assert.equal((await connectWithBoot(client, device, "again")).interactive, "again");
  } finally {
    await client.close();
    device.stop();
  }
});

// As withSession, on a device the caller keeps.
async function withSessionOn(device, body) {
  const client = await startClient(device);
  try {
    await connectWithBoot(client, device);
    await body(client, device);
  } finally {
    await client.close();
  }
}
