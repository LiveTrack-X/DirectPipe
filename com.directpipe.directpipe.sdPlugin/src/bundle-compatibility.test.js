// SPDX-License-Identifier: GPL-3.0-or-later

const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const vm = require("node:vm");
const { EventEmitter, once } = require("node:events");
const { test } = require("node:test");
const { WebSocketServer } = require("ws");

const root = path.resolve(__dirname, "..");
const bundle = fs.readFileSync(path.join(root, "bin/plugin.js"), "utf8");
const manifest = JSON.parse(fs.readFileSync(path.join(root, "manifest.json"), "utf8"));

function fixture(t, definition, port) {
    const directory = fs.mkdtempSync(path.join(os.tmpdir(), "DirectPipe-SDK-"));
    fs.writeFileSync(path.join(directory, "manifest.json"), JSON.stringify(definition));
    const processShim = new EventEmitter();
    Object.assign(processShim, {
        argv: [process.execPath, "plugin.js", "-port", String(port), "-pluginUUID", "fixture-plugin",
            "-registerEvent", "registerPlugin", "-info", JSON.stringify({
                application: { version: manifest.Software.MinimumVersion, platform: "windows", language: "en" },
                plugin: { uuid: manifest.UUID, version: manifest.Version },
                devices: [{ id: "owned-device", name: "Owned fixture", type: 0, size: { columns: 5, rows: 3 } }],
            })],
        execArgv: [], env: {}, platform: process.platform, versions: process.versions,
        version: process.version, cwd: () => directory, nextTick: process.nextTick.bind(process),
        stdout: process.stdout, stderr: process.stderr,
    });
    const udp = new EventEmitter();
    const binds = [];
    udp.bind = (...args) => binds.push(args); // Never opens a port or emits listening.
    udp.close = () => {};
    const timers = new Set();
    const intervals = new Set();
    const context = {
        module: { exports: {} }, exports: {}, Buffer, console, URL, TextEncoder, TextDecoder,
        AbortController, AbortSignal, crypto: require("node:crypto").webcrypto,
        process: processShim, __dirname: directory, __filename: path.join(directory, "plugin.js"),
        setTimeout: (...args) => { const timer = setTimeout(...args); timers.add(timer); return timer; },
        clearTimeout, setInterval: (...args) => { const timer = setInterval(...args); intervals.add(timer); return timer; },
        clearInterval, setImmediate, clearImmediate, queueMicrotask,
        fetch: async () => { throw new Error("Live DirectPipe HTTP access is disabled in this fixture"); },
        require: (name) => {
            if (name === "dgram" || name === "node:dgram") return { createSocket: () => udp };
            if (name === "process" || name === "node:process") return processShim;
            return require(name);
        },
    };
    t.after(() => {
        for (const timer of timers) clearTimeout(timer);
        for (const timer of intervals) clearInterval(timer);
        fs.rmSync(directory, { recursive: true, force: true });
    });
    return { execute: () => vm.runInNewContext(bundle, context, { filename: "plugin.js" }), context, binds, udp };
}

test("actual bundle registers every unchanged manifest action with the real SDK", (t) => {
    assert.equal(manifest.Actions.length, 10);
    for (const action of manifest.Actions) {
        const missing = { ...manifest, Actions: manifest.Actions.filter((item) => item.UUID !== action.UUID) };
        const instance = fixture(t, missing, 0);
        assert.throws(instance.execute, (error) => error.message.includes(`not found within the manifest: ${action.UUID}`));
        assert.equal(instance.binds.length, 0);
    }
});

test("actual bundle routes all existing actions from the SDK to DirectPipe", { timeout: 10000 }, async (t) => {
    const deck = new WebSocketServer({ host: "127.0.0.1", port: 0 });
    const host = new WebSocketServer({ host: "127.0.0.1", port: 0 });
    t.after(() => {
        for (const server of [deck, host]) {
            for (const socket of server.clients) socket.terminate();
            server.close();
        }
    });
    await Promise.all([once(deck, "listening"), once(host, "listening")]);
    const deckConnected = once(deck, "connection");
    let dpClient;
    t.after(() => dpClient?.disconnect());
    const instance = fixture(t, manifest, deck.address().port);
    instance.context.fetch = async (url) => {
        const pathname = new URL(url).pathname;
        if (pathname === "/api/perf") return { ok: true, json: async () => ({}) };
        if (pathname === "/api/plugin/2/params") {
            return { ok: true, json: async () => [{ index: 3, value: 0.5, defaultValue: 0.25 }] };
        }
        throw new Error(`Unexpected fixture request: ${pathname}`);
    };
    instance.execute();
    ({ dpClient } = instance.context.module.exports);

    const [deckSocket] = await deckConnected;
    const [raw] = await once(deckSocket, "message");
    assert.deepEqual(JSON.parse(raw), { event: "registerPlugin", uuid: "fixture-plugin" });
    assert.deepEqual(instance.binds, [[8767, "127.0.0.1"]]);

    const hostConnected = once(host, "connection");
    instance.udp.emit("message", Buffer.from(`DIRECTPIPE_READY:${host.address().port}`));
    const [hostSocket] = await hostConnected;
    const stateReceived = once(dpClient, "state");
    hostSocket.send(JSON.stringify({ type: "state", data: { muted: false } }));
    await stateReceived;

    const scenarios = [
        ["bypass-toggle", "Keypad", ["keyDown", "keyUp"], { pluginNumber: 2 }, "plugin_bypass", { index: 1 }],
        ["volume-control", "Keypad", ["keyDown"], { target: "monitor" }, "toggle_mute", { target: "monitor" }],
        ["preset-switch", "Keypad", ["keyDown"], { slotIndex: "2" }, "switch_preset_slot", { slot: 2 }],
        ["monitor-toggle", "Keypad", ["keyDown"], {}, "monitor_toggle", {}],
        ["panic-mute", "Keypad", ["keyDown", "keyUp"], {}, "panic_mute", { muted: true }],
        ["ipc-toggle", "Keypad", ["keyDown"], {}, "ipc_toggle", {}],
        ["recording-toggle", "Keypad", ["keyDown"], {}, "recording_toggle", {}],
        ["performance-monitor", "Encoder", ["dialDown"], {}, "xrun_reset", {}],
        ["plugin-param", "Encoder", ["dialDown"], { pluginIndex: 2, paramIndex: 3 },
            "set_plugin_parameter", { pluginIndex: 2, paramIndex: 3, value: 0.25 }],
        ["preset-bar", "Encoder", ["dialRotate"], {}, "next_preset", {}],
    ];
    assert.deepEqual(scenarios.map(([id]) => `${manifest.UUID}.${id}`).sort(),
        manifest.Actions.map(({ UUID }) => UUID).sort());

    for (const [id, controller, events, settings, action, params] of scenarios) {
        await t.test(id, { timeout: 2000 }, async (scenario) => {
            const message = {
                action: `${manifest.UUID}.${id}`, context: `owned-${id}`, device: "owned-device",
                payload: { controller, settings, state: 0, isInMultiAction: false, ticks: 1, pressed: false,
                    coordinates: { column: 0, row: 0 } },
            };
            const command = once(hostSocket, "message", { signal: scenario.signal });
            for (const event of ["willAppear", ...events]) {
                deckSocket.send(JSON.stringify({ ...message, event }));
            }
            const [request] = await command;
            assert.deepEqual(JSON.parse(request), { type: "action", action, params });
            deckSocket.send(JSON.stringify({ ...message, event: "willDisappear" }));
        });
    }
});
