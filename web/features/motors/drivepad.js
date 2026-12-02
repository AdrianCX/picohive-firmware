// --- Drive pad -----------------------------------------------------------------
// A stick to drag, the arrow keys (or WASD) and a gamepad's left stick, sent
// as drive/<forward>/<turn> every 50 ms while it moves, and again every 300 ms
// while held still. The board mixes that into its motors by their role and
// stops them on its own when nothing comes for its timeout, so a dropped link
// cannot leave the car driving off.
//
// It goes into the element page.yaml names (motors: { pad: <id> }), and only
// listens to keys and the gamepad while that element is on screen.

var DRIVEPAD_IN = "{{pad}}";
var DRIVEPAD_TICK_MS = 50;
var DRIVEPAD_KEEPALIVE_MS = 300;
var DRIVEPAD_DEADZONE = 0.10;
var DRIVEPAD_KEY = "motors.drivepad";

var drivepad = {
    x: 0, y: 0,                 // the stick, -1..1, + right and forward
    dragging: false,
    keys: {},
    sent: null, sentAt: 0,
    speed: 60, flipFB: false, flipLR: false,
    wasLive: false,
    panel: null,
};

function drivepadSaved() {
    try {
        var saved = JSON.parse(localStorage.getItem(DRIVEPAD_KEY) || "null");
        if (saved) {
            if (saved.speed >= 10 && saved.speed <= 100) drivepad.speed = saved.speed;
            drivepad.flipFB = !!saved.fb;
            drivepad.flipLR = !!saved.lr;
        }
    } catch (e) {}
}

function drivepadSave() {
    try {
        localStorage.setItem(DRIVEPAD_KEY, JSON.stringify({ speed: drivepad.speed, fb: drivepad.flipFB, lr: drivepad.flipLR }));
    } catch (e) {}
}

function drivepadBuild(host) {
    var panel = document.createElement("div");
    panel.className = "drivepad-panel";
        panel.innerHTML =
        '<div class="drivepad-head"><b data-t="pad.title"></b>' +
        '<input type="button" data-dp="stop" data-t="pad.stop" value="Stop" title="space"></div>' +
        '<div class="drivepad" data-dp="pad" tabindex="0" role="application">' +
        '<i class="dp-h"></i><i class="dp-v"></i><i class="dp-dead" data-dp="dead"></i><i class="dp-knob" data-dp="knob"></i></div>' +
        '<div class="drivepad-out"><div><span data-t="pad.forward"></span><b data-dp="fwd">0</b></div>' +
        '<div><span data-t="pad.turn"></span><b data-dp="turn">0</b></div></div>' +
        '<div class="drivepad-row"><label><span data-t="pad.speed"></span>&nbsp;<b data-dp="speed_out"></b></label>' +
        '<input type="range" data-dp="speed" min="10" max="100" step="5"></div>' +
        '<div class="drivepad-row"><label><input type="checkbox" data-dp="fb"><span data-t="pad.flipFB"></span></label>' +
        '<label><input type="checkbox" data-dp="lr"><span data-t="pad.flipLR"></span></label></div>' +
        '<div class="drivepad-note" data-dp="note"></div>';
    host.appendChild(panel);
    drivepad.panel = panel;

    panel.querySelectorAll("[data-t]").forEach(function (el) {
        if (el.tagName === "INPUT") el.value = T(el.dataset.t);
        else el.textContent = T(el.dataset.t);
    });
    drivepadPart("pad").setAttribute("aria-label", T("pad.title"));
}

// One of the pad's own parts, by its data-dp name.
function drivepadPart(name) {
    return drivepad.panel ? drivepad.panel.querySelector('[data-dp="' + name + '"]') : null;
}

function drivepadLive() {
    var panel = drivepad.panel;
    return !!panel && (panel.offsetParent !== null) && !document.hidden;
}

function drivepadNote(text) {
    var note = drivepadPart("note");
    if (note) note.textContent = text;
}

function drivepadPaint(out) {
    var pad = drivepadPart("pad");
    var knob = drivepadPart("knob");
    if (!pad || !knob) return;

    var box = pad.getBoundingClientRect();
    knob.style.transform = "translate(" + (drivepad.x * box.width / 2) + "px, " + (-drivepad.y * box.height / 2) + "px)";
    var speed = Math.min(1, Math.max(Math.abs(out.forward), Math.abs(out.turn)) / 100);
    knob.style.background = (out.forward || out.turn) ? "hsl(" + Math.round(120 - speed * 120) + ", 80%, 46%)" : "#8b9095";

    drivepadPart("fwd").textContent = out.forward;
    drivepadPart("turn").textContent = out.turn;

    var dead = drivepadPart("dead");
    dead.style.width = dead.style.height = (box.width * DRIVEPAD_DEADZONE) + "px";
}

// The stick, past its dead zone, at the chosen top speed.
function drivepadOutput() {
    var x = drivepad.x, y = drivepad.y;
    var m = Math.sqrt(x * x + y * y);

    if (m < DRIVEPAD_DEADZONE) return { forward: 0, turn: 0 };
    if (m > 1) { x /= m; y /= m; m = 1; }

    var scale = ((m - DRIVEPAD_DEADZONE) / (1 - DRIVEPAD_DEADZONE)) / m * (drivepad.speed / 100);
    if (drivepad.flipFB) y = -y;
    if (drivepad.flipLR) x = -x;

    return { forward: Math.round(y * scale * 100), turn: Math.round(x * scale * 100) };
}

function drivepadSend(out, force) {
    var same = drivepad.sent && drivepad.sent.forward === out.forward && drivepad.sent.turn === out.turn;
    var moving = out.forward || out.turn;

    if (!force && same && (!moving || (Date.now() - drivepad.sentAt) < DRIVEPAD_KEEPALIVE_MS)) return;

    if (!handler.ws || handler.ws.readyState !== WebSocket.OPEN) {
        drivepadNote(T("pad.noLink"));
        drivepad.sent = null;
        return;
    }

    if (!handler.send(new Blob(["/rc/drive/" + out.forward + "/" + out.turn]), "drive", true, false)) {
        drivepad.sent = null;
        return;
    }

    drivepad.sent = out;
    drivepad.sentAt = Date.now();
    drivepadNote("");
}

function drivepadCentre() {
    drivepad.x = drivepad.y = 0;
    drivepad.dragging = false;
}

function drivepadStop() {
    drivepad.keys = {};
    drivepadCentre();
    var out = { forward: 0, turn: 0 };
    drivepadPaint(out);
    drivepadSend(out, true);
}

function drivepadFromKeys() {
    if (drivepad.dragging) return;
    var x = (drivepad.keys.right ? 1 : 0) - (drivepad.keys.left ? 1 : 0);
    var y = (drivepad.keys.up ? 1 : 0) - (drivepad.keys.down ? 1 : 0);
    var m = Math.sqrt(x * x + y * y) || 1;
    drivepad.x = x / m;
    drivepad.y = y / m;
}

// A gamepad's left stick, or the right one's x for turning, whichever moves more.
function drivepadFromGamepad() {
    if (drivepad.dragging || Object.keys(drivepad.keys).length || !navigator.getGamepads) return;

    var pads = navigator.getGamepads();
    for (var i = 0; i < pads.length; i++) {
        var gp = pads[i];
        if (!gp || gp.axes.length < 2) continue;

        var turn = gp.axes[0];
        if (gp.axes.length >= 3 && Math.abs(gp.axes[2]) > Math.abs(turn)) turn = gp.axes[2];
        var forward = -gp.axes[1];

        if (Math.abs(turn) < DRIVEPAD_DEADZONE && Math.abs(forward) < DRIVEPAD_DEADZONE) {
            if (drivepad.gamepad) { drivepad.gamepad = false; drivepadCentre(); }
            continue;
        }

        drivepad.gamepad = true;
        drivepad.x = Math.max(-1, Math.min(1, turn));
        drivepad.y = Math.max(-1, Math.min(1, forward));
        return;
    }
}

function drivepadTick() {
    var live = drivepadLive();

    if (!live) {
        if (drivepad.wasLive) {
            drivepad.wasLive = false;
            drivepadStop();
        }
        return;
    }

    drivepad.wasLive = true;
    drivepadFromGamepad();

    var out = drivepadOutput();
    drivepadPaint(out);
    drivepadSend(out, false);
}

var DRIVEPAD_KEYS = {
    arrowup: "up", arrowdown: "down", arrowleft: "left", arrowright: "right",
    w: "up", s: "down", a: "left", d: "right",
};

function drivepadTyping(event) {
    var tag = (event.target && event.target.tagName) ? event.target.tagName.toLowerCase() : "";
    return (tag === "input" && event.target.type !== "range" && event.target.type !== "checkbox")
        || tag === "select" || tag === "textarea";
}

function drivepadBind() {
    var pad = drivepadPart("pad");

    var at = function (event) {
        var box = pad.getBoundingClientRect();
        drivepad.x = Math.max(-1, Math.min(1, ((event.clientX - box.left) / box.width) * 2 - 1));
        drivepad.y = -Math.max(-1, Math.min(1, ((event.clientY - box.top) / box.height) * 2 - 1));
    };

    pad.addEventListener("pointerdown", function (event) {
        pad.setPointerCapture(event.pointerId);
        drivepad.dragging = true;
        pad.focus();
        at(event);
        event.preventDefault();
    });
    pad.addEventListener("pointermove", function (event) {
        if (drivepad.dragging) { at(event); event.preventDefault(); }
    });
    var letGo = function () {
        if (!drivepad.dragging) return;
        drivepadCentre();
        drivepadSend({ forward: 0, turn: 0 }, true);
    };
    ["pointerup", "pointercancel", "lostpointercapture"].forEach(function (name) { pad.addEventListener(name, letGo); });

    drivepadPart("stop").addEventListener("click", drivepadStop);

    var speed = drivepadPart("speed");
    var speedOut = drivepadPart("speed_out");
    speed.value = drivepad.speed;
    speedOut.textContent = drivepad.speed + "%";
    speed.addEventListener("input", function () {
        drivepad.speed = Number(speed.value);
        speedOut.textContent = drivepad.speed + "%";
        drivepadSave();
    });

    [["fb", "flipFB"], ["lr", "flipLR"]].forEach(function (f) {
        var box = drivepadPart(f[0]);
        box.checked = drivepad[f[1]];
        box.addEventListener("change", function () { drivepad[f[1]] = box.checked; drivepadSave(); });
    });

    document.addEventListener("keydown", function (event) {
        if (!drivepadLive() || drivepadTyping(event) || event.ctrlKey || event.metaKey || event.altKey) return;
        var key = event.key.toLowerCase();

        if (key === " ") { drivepadStop(); event.preventDefault(); return; }

        var way = DRIVEPAD_KEYS[key];
        if (!way) return;
        event.preventDefault();
        if (!drivepad.keys[way]) { drivepad.keys[way] = true; drivepadFromKeys(); }
    });

    document.addEventListener("keyup", function (event) {
        var way = DRIVEPAD_KEYS[event.key.toLowerCase()];
        if (!way || !drivepad.keys[way]) return;
        delete drivepad.keys[way];
        drivepadFromKeys();
    });

    // Keys let go while the window was elsewhere never come back up.
    window.addEventListener("blur", function () { if (Object.keys(drivepad.keys).length) drivepadStop(); });
    window.addEventListener("pagehide", function () {
        if (drivepad.sent && (drivepad.sent.forward || drivepad.sent.turn)) drivepadStop();
    });
}

var DRIVEPAD_SURFACE_REACH = 0.25;

function drivepadSurface(el, active) {
    var origin = null;

    var end = function (event) {
        if (!origin || (event && event.pointerId !== origin.id)) return;
        origin = null;
        drivepadCentre();
        drivepadSend({ forward: 0, turn: 0 }, true);
    };

    el.addEventListener("pointerdown", function (event) {
        if (origin || !drivepad.panel || !active()) return;
        origin = { id: event.pointerId, x: event.clientX, y: event.clientY };
        try { el.setPointerCapture(event.pointerId); } catch (e) {}
        drivepad.keys = {};
        drivepad.dragging = true;
        drivepad.x = drivepad.y = 0;
        event.preventDefault();
    });
    el.addEventListener("pointermove", function (event) {
        if (!origin || event.pointerId !== origin.id) return;
        var reach = Math.max(40, Math.min(window.innerWidth, window.innerHeight) * DRIVEPAD_SURFACE_REACH);
        drivepad.x = Math.max(-1, Math.min(1, (event.clientX - origin.x) / reach));
        drivepad.y = Math.max(-1, Math.min(1, -(event.clientY - origin.y) / reach));
        event.preventDefault();
    });
    ["pointerup", "pointercancel", "lostpointercapture"].forEach(function (name) { el.addEventListener(name, end); });

    return function () { if (origin) end({ pointerId: origin.id }); };
}

document.addEventListener("DOMContentLoaded", function () {
    if (!DRIVEPAD_IN) return;
    var host = document.getElementById(DRIVEPAD_IN);
    if (!host) {
        console.log("drive pad: no element #" + DRIVEPAD_IN + " to go in");
        return;
    }

    drivepadSaved();
    drivepadBuild(host);
    drivepadBind();
    setInterval(drivepadTick, DRIVEPAD_TICK_MS);
});
