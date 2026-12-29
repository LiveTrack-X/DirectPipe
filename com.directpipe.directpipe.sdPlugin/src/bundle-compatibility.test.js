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

test("the bundled client never replays a previous endpoint's disconnected keys", { timeout: 9500 }, async (t) => {
    const events = new EventEmitter();
    const local = { host: "127.0.0.1", port: 0 };
    const deck = new WebSocketServer(local);
    const slow = new WebSocketServer({
        ...local,
        verifyClient: (_info, respond) => events.emit("handshake", respond),
    });
    const next = new WebSocketServer(local);
    let rejectHandshake;
    let client;
    t.after(() => {
        client?.disconnect();
        rejectHandshake?.(false, 400);
        for (const server of [next, slow, deck]) {
            for (const socket of server.clients) socket.terminate();
            server.close();
        }
    });
    await Promise.all([deck, slow, next].map(server => once(server, "listening")));
    const deckConnected = once(deck, "connection");
    const instance = fixture(t, manifest, deck.address().port);
    instance.execute();
    client = instance.context.module.exports.dpClient;
    const [deckSocket] = await deckConnected;
    const [register] = await once(deckSocket, "message");
    assert.equal(JSON.parse(register).event, "registerPlugin");

    const announce = server => instance.udp.emit("message", Buffer.from("DIRECTPIPE_READY:" + server.address().port));
    const handshake = once(events, "handshake");
    announce(slow);
    [rejectHandshake] = await handshake;

    const press = (id, settings = {}) => {
        const message = {
            action: manifest.UUID + "." + id, context: "test-" + id, device: "owned-device",
            payload: { controller: "Keypad", settings, state: 0, isInMultiAction: false,
                coordinates: { column: 0, row: 0 } },
        };
        for (const event of ["willAppear", "keyDown", "keyUp", "willDisappear"]) {
            deckSocket.send(JSON.stringify({ ...message, event }));
        }
    };
    const attempts = [];
    const send = client.sendAction.bind(client);
    client.sendAction = (name, params) => {
        const sent = send(name, params);
        attempts.push({ name, sent });
        if (attempts.length === 3) events.emit("attempted");
        return sent;
    };
    const attempted = once(events, "attempted");
    const rejected = once(events, "panicRejected", { signal: t.signal });
    deckSocket.on("message", data => {
        const { event, context } = JSON.parse(data);
        if (event === "showAlert" && context === "test-panic-mute") events.emit("panicRejected");
    });
    press("recording-toggle");
    press("monitor-toggle");
    press("preset-switch", { slotIndex: "2" });
    press("panic-mute");
    await Promise.all([attempted, rejected]);
    assert.deepEqual(attempts.map(entry => entry.name), ["recording_toggle", "monitor_toggle", "switch_preset_slot"]);
    assert.ok(attempts.every(entry => !entry.sent));

    const nextConnection = once(next, "connection");
    announce(next);
    const [host] = await nextConnection;
    const received = [];
    host.on("message", data => received.push(JSON.parse(data.toString())));
    await t.test("encoder events expire before initial state", { timeout: 3000 }, async (scenario) => {
        const volume = {
            action: manifest.UUID + ".volume-control", context: "test-volume", device: "owned-device",
            payload: { controller: "Encoder", settings: { target: "output" }, ticks: 1, pressed: false,
                coordinates: { column: 0, row: 0 }, state: 0, isInMultiAction: false },
        };
        const param = {
            ...volume, action: manifest.UUID + ".plugin-param", context: "test-param",
            payload: { ...volume.payload, settings: { pluginIndex: 2, paramIndex: 3 } },
        };
        instance.context.fetch = async () => ({
            ok: true, json: async () => [{ index: 3, value: 0.5, defaultValue: 0.25 }],
        });
        const alerts = [];
        const rejectedDials = once(events, "dialsRejected", { signal: scenario.signal });
        deckSocket.on("message", data => {
            const message = JSON.parse(data);
            if (message.event === "showAlert" && ["test-volume", "test-param"].includes(message.context)) {
                alerts.push(message.context);
                if (alerts.length === 4) events.emit("dialsRejected");
            }
        });
        for (const [message, last] of [[volume, "dialRotate"], [param, "dialDown"]]) {
            for (const event of ["willAppear", "dialRotate", last])
                deckSocket.send(JSON.stringify({ ...message, event }));
        }
        await rejectedDials;
        assert.deepEqual(alerts.sort(), ["test-param", "test-param", "test-volume", "test-volume"]);
        const state = once(client, "state", { signal: scenario.signal });
        host.send(JSON.stringify({ type: "state", data: { muted: false, volumes: { output: 0.25 } } }));
        await state;
        await new Promise(resolve => setTimeout(resolve, 90));
        assert.deepEqual(received, []);
        const command = once(host, "message", { signal: scenario.signal });
        deckSocket.send(JSON.stringify({ ...volume, event: "dialRotate" }));
        const [request] = await command;
        assert.deepEqual(JSON.parse(request), {
            type: "action", action: "set_volume", params: { target: "output", value: 0.3 },
        });
        for (const message of [param, volume])
            deckSocket.send(JSON.stringify({ ...message, event: "willDisappear" }));
    });
    for (const id of ["recording-toggle", "monitor-toggle"]) {
        const command = once(host, "message", { signal: t.signal });
        press(id);
        await command;
    }
    assert.deepEqual(received.map(msg => msg.action), ["set_volume", "recording_toggle", "monitor_toggle"]);
});
