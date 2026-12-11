// Drives a SixButtonUI device through this package's MCP server, for test
// suites: starts the server as a child process, holds one session at a time,
// and returns, for each press, the screen the press led to.
//
// The device sends a screen only when it redraws, with no acknowledgement of
// a press. So press() waits a while for a newer screen and takes none as
// "nothing changed", waits past popups shown while an action runs, and takes
// the last of a burst of redraws.

import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StdioClientTransport } from "@modelcontextprotocol/sdk/client/stdio.js";
import { fileURLToPath } from "node:url";

export type Button = "UP" | "DN" | "LF" | "RT" | "EN" | "ME";

export interface Screen {
  type: string;
  id: number | null;
  title: string;
  instr: string;
  interactive: string;
  footer: string;
  cursor: string;
  cursorPos: number;
  hasNext: boolean;
  hasPrev: boolean;
  isSelected: boolean;
  isSelectable: boolean;
  isCancelable: boolean;
  display: string[] | null;
  receivedAt: string;
}

export interface TestClientOptions {
  /** The server to run; defaults to this package's dist/index.js. */
  serverPath?: string;
  /** Added to this process's environment for the server. */
  env?: Record<string, string>;
  /** How long press() waits for a redraw before taking none as no change. */
  noRedrawMs?: number;
  /** How long a screen must stand, with no newer one, before press() returns it. */
  settleMs?: number;
  /** How long press() waits past popups shown while an action runs. */
  actionTimeoutMs?: number;
}

const POLL_MS = 20;

/** A popup the app shows while an action runs (e.g. "Saving..."), which goes away by itself. */
export function isTransientPopup(s: Screen): boolean {
  return s.type === "POPUP" && !s.isCancelable && s.id === null;
}

function sleep(ms: number): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

export class SixButtonTestClient {
  private sessionOpen = false;
  private readonly noRedrawMs: number;
  private readonly settleMs: number;
  private readonly actionTimeoutMs: number;

  private constructor(
    private readonly client: Client,
    options: TestClientOptions,
  ) {
    this.noRedrawMs = options.noRedrawMs ?? 400;
    this.settleMs = options.settleMs ?? 100;
    this.actionTimeoutMs = options.actionTimeoutMs ?? 10000;
  }

  static async start(options: TestClientOptions = {}): Promise<SixButtonTestClient> {
    const serverPath = options.serverPath ?? fileURLToPath(new URL("index.js", import.meta.url));
    const env: Record<string, string> = {};
    for (const [key, value] of Object.entries(process.env)) {
      if (value !== undefined) env[key] = value;
    }
    const transport = new StdioClientTransport({
      command: process.execPath,
      args: [serverPath],
      env: { ...env, ...options.env },
    });
    const client = new Client({ name: "sixbutton-test-client", version: "0.1.0" });
    await client.connect(transport);
    return new SixButtonTestClient(client, options);
  }

  /** Starts a session, which resets the board, and returns its first screen. */
  async connect(port?: string): Promise<Screen> {
    await this.call("connect", port ? { port } : {});
    this.sessionOpen = true;
    return this.screen();
  }

  async disconnect(): Promise<void> {
    this.sessionOpen = false;
    await this.call("disconnect", {});
  }

  /** Ends the session and starts another, rebooting the board. */
  async restart(): Promise<Screen> {
    await this.disconnect();
    return this.connect();
  }

  /** Ends any session and the server. Never throws, so a suite can always call it. */
  async close(): Promise<void> {
    try {
      if (this.sessionOpen) await this.disconnect();
    } catch {
      // the server ends anyway, releasing the port
    }
    try {
      await this.client.close();
    } catch {
      // already gone
    }
  }

  /** The last screen the device sent. */
  async screen(): Promise<Screen> {
    const text = await this.call("read_view_model", {});
    try {
      return JSON.parse(text) as Screen;
    } catch {
      throw new Error(text);
    }
  }

  /** Presses a button and returns the screen it led to (see the file comment). */
  async press(button: Button, long = false): Promise<Screen> {
    let latest = await this.screen();
    await this.call("press", { button, long });
    latest = await this.newerThan(latest, this.noRedrawMs);
    const actionEnds = Date.now() + this.actionTimeoutMs;
    while (isTransientPopup(latest)) {
      const waitMs = actionEnds - Date.now();
      const next = waitMs > 0 ? await this.newerThan(latest, waitMs) : latest;
      if (next === latest) {
        throw new Error(`"${latest.interactive}" was still showing after ${this.actionTimeoutMs} ms`);
      }
      latest = next;
    }
    let settled = false;
    while (!settled) {
      const next = await this.newerThan(latest, this.settleMs);
      settled = next === latest;
      latest = next;
    }
    return latest;
  }

  async up(times = 1): Promise<Screen> {
    return this.pressTimes("UP", times);
  }

  async down(times = 1): Promise<Screen> {
    return this.pressTimes("DN", times);
  }

  async left(times = 1): Promise<Screen> {
    return this.pressTimes("LF", times);
  }

  async right(times = 1): Promise<Screen> {
    return this.pressTimes("RT", times);
  }

  async enter(): Promise<Screen> {
    return this.press("EN");
  }

  async menu(): Promise<Screen> {
    return this.press("ME");
  }

  /** Presses a button until done(screen), throwing after maxPresses presses. */
  async pressUntil(button: Button, done: (s: Screen) => boolean, maxPresses = 20): Promise<Screen> {
    let screen = await this.screen();
    for (let presses = 0; !done(screen); presses++) {
      if (presses === maxPresses) {
        throw new Error(`${button} pressed ${maxPresses} times without reaching the screen wanted`);
      }
      screen = await this.press(button);
    }
    return screen;
  }

  /** Dismisses a popup that can be dismissed; otherwise returns the screen as it is. */
  async dismissPopup(): Promise<Screen> {
    const screen = await this.screen();
    return screen.type === "POPUP" && screen.isCancelable ? this.press("EN") : screen;
  }

  private async pressTimes(button: Button, times: number): Promise<Screen> {
    let screen = await this.screen();
    for (let i = 0; i < times; i++) {
      screen = await this.press(button);
    }
    return screen;
  }

  // Returns the first screen received after since, or since itself if none
  // arrives within waitMs.
  private async newerThan(since: Screen, waitMs: number): Promise<Screen> {
    const ends = Date.now() + waitMs;
    let screen = since;
    while (screen.receivedAt === since.receivedAt && Date.now() < ends) {
      await sleep(POLL_MS);
      screen = await this.screen();
    }
    return screen.receivedAt === since.receivedAt ? since : screen;
  }

  private async call(name: string, args: Record<string, unknown>): Promise<string> {
    const result = await this.client.callTool({ name, arguments: args });
    const content = result.content as Array<{ type: string; text?: string }>;
    const text = content.map((c) => c.text ?? "").join("\n");
    if (result.isError) {
      throw new Error(`${name}: ${text}`);
    }
    return text;
  }
}
