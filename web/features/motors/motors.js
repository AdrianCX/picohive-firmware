// --- Motors: the list on the Config page -------------------------------------
// config.motors.list is an array, which data-config fields cannot hold, so the
// rows are built here when the settings come in and written back before a save.
// Pin numbers are checked here as well as on the board, so a mistake shows up
// before it is sent. The test buttons move the motor of that row on the board
// as it is now: save first after changing a row.

var MOTORS_MAX = 8;
var MOTORS_GPIO_COUNT = 30;              // Pico W / Pico 2 W
var MOTORS_WIFI_PINS = [23, 24, 25, 29]; // the wifi chip's
var MOTORS_TEST_MS = 500;                // each press runs this long, repeated while held
var MOTORS_TEST_REPEAT_MS = 250;
var MOTORS_ROLES = ["left", "right", "drive", "steer", "none"];

function motorsRoleLabel(role) { return T("motors.role_" + role); }

function motorsCell(row, child) {
    var td = document.createElement("td");
    if (child) td.appendChild(child);
    row.appendChild(td);
    return td;
}

function motorsInput(type, cls, value, attrs) {
    var input = document.createElement("input");
    input.type = type;
    input.className = cls;
    if (type === "checkbox") input.checked = !!value;
    else input.value = (value === undefined || value === null) ? "" : value;
    for (var k in (attrs || {})) input.setAttribute(k, attrs[k]);
    return input;
}

function motorsSelect(cls, choices, value) {
    var select = document.createElement("select");
    select.className = cls;
    choices.forEach(function (c) {
        var option = document.createElement("option");
        option.value = c[0];
        option.textContent = c[1];
        select.appendChild(option);
    });
    select.value = value;
    if (select.selectedIndex < 0) select.selectedIndex = 0;
    return select;
}

function motorsNumber() {
    document.querySelectorAll("#motors_rows tr").forEach(function (row, i) {
        row.querySelector(".motors-n").textContent = i + 1;
    });
}

// Hold to run: the board stops each run on its own after MOTORS_TEST_MS, so a
// lost link or a closed tab cannot leave a motor running.
function motorsTestButton(text, sign) {
    var button = motorsInput("button", "motors-test", text);
    var timer = null;

    var send = function () {
        var row = button.closest("tr");
        var index = Array.prototype.indexOf.call(row.parentNode.children, row) + 1;
        var power = Math.max(1, Math.min(100, Number(document.getElementById("motors_test_power").value) || 50));
        handler.send(new Blob(["/rc/motor/" + index + "/" + (sign * power) + "/" + MOTORS_TEST_MS]), "motor", true, false);
    };
    var stop = function () {
        if (!timer) return;
        clearInterval(timer);
        timer = null;
        button.classList.remove("held");
        var row = button.closest("tr");
        var index = Array.prototype.indexOf.call(row.parentNode.children, row) + 1;
        handler.send(new Blob(["/rc/motor/" + index + "/0"]), "motor", true, false);
    };

    button.addEventListener("pointerdown", function (event) {
        event.preventDefault();
        button.setPointerCapture(event.pointerId);
        button.classList.add("held");
        send();
        timer = setInterval(send, MOTORS_TEST_REPEAT_MS);
    });
    ["pointerup", "pointercancel", "lostpointercapture"].forEach(function (name) { button.addEventListener(name, stop); });
    button.addEventListener("contextmenu", function (event) { event.preventDefault(); });
    return button;
}

function motorsAddRow(motor) {
    var body = document.getElementById("motors_rows");
    if (!body) return;
    if (body.children.length >= MOTORS_MAX) {
        hudToast("bad", T("motors.tooMany").replace("%n", MOTORS_MAX));
        return;
    }

    motor = motor || { name: "", a: "", b: "", mode: "inin", sleep: "", role: "none", rev: false };

    var row = document.createElement("tr");
    var n = document.createElement("span");
    n.className = "motors-n";
    motorsCell(row, n);
    motorsCell(row, motorsInput("text", "motors-name", motor.name, { maxlength: "23", spellcheck: "false" }));
    motorsCell(row, motorsSelect("motors-mode", [["inin", "IN1/IN2"], ["phen", "PH/EN"]], motor.mode));
    motorsCell(row, motorsInput("number", "motors-a", motor.a, { min: "0", max: String(MOTORS_GPIO_COUNT - 1) }));
    motorsCell(row, motorsInput("number", "motors-b", motor.b, { min: "0", max: String(MOTORS_GPIO_COUNT - 1) }));
    motorsCell(row, motorsInput("number", "motors-sleep", (motor.sleep === undefined || motor.sleep < 0) ? "" : motor.sleep,
                                { min: "0", max: String(MOTORS_GPIO_COUNT - 1), placeholder: "—" }));
    motorsCell(row, motorsSelect("motors-role", MOTORS_ROLES.map(function (r) { return [r, motorsRoleLabel(r)]; }), motor.role));
    motorsCell(row, motorsInput("checkbox", "motors-rev", motor.rev));

    var test = motorsCell(row);
    test.appendChild(motorsTestButton("◀", -1));
    test.appendChild(document.createTextNode(" "));
    test.appendChild(motorsTestButton("▶", 1));

    var remove = motorsInput("button", "motors-remove", "×", { title: T("motors.remove") });
    remove.addEventListener("click", function () { row.remove(); motorsNumber(); });
    motorsCell(row, remove);

    body.appendChild(row);
    motorsNumber();
}

function motorsPin(text) {
    text = String(text).trim();
    return /^\d+$/.test(text) ? Number(text) : (text === "" ? null : NaN);
}

// The rows as config.motors.list, or a reason they cannot be saved.
function motorsRows() {
    var list = [];
    var used = {};
    var sleeps = [];
    var problem = "";

    document.querySelectorAll("#motors_rows tr").forEach(function (row, i) {
        row.classList.remove("motors-bad");
        var get = function (cls) { return row.querySelector("." + cls); };
        var motor = {
            name: get("motors-name").value.trim() || ("motor " + (i + 1)),
            mode: get("motors-mode").value,
            a: motorsPin(get("motors-a").value),
            b: motorsPin(get("motors-b").value),
            sleep: motorsPin(get("motors-sleep").value),
            role: get("motors-role").value,
            rev: get("motors-rev").checked,
        };

        var bad = function (why) {
            if (!problem) problem = T("motors.row").replace("%n", i + 1) + why;
            row.classList.add("motors-bad");
        };
        var check = function (pin, what) {
            if (pin === null || isNaN(pin)) return bad(what + T("motors.needPin"));
            if (pin >= MOTORS_GPIO_COUNT) return bad(what + " " + pin + T("motors.noGpio"));
            if (MOTORS_WIFI_PINS.indexOf(pin) >= 0) return bad(what + " " + pin + T("motors.wifiPin"));
        };

        check(motor.a, motor.mode === "phen" ? "PH" : "IN1");
        check(motor.b, motor.mode === "phen" ? "EN" : "IN2");
        if (motor.a === motor.b && motor.a !== null) bad(T("motors.samePin"));
        var labels = (motor.mode === "phen") ? ["PH", "EN"] : ["IN1", "IN2"];
        [motor.a, motor.b].forEach(function (pin, k) {
            if (pin === null || isNaN(pin)) return;
            if (used[pin]) bad(labels[k] + " " + pin + T("motors.pinTaken").replace("%n", used[pin]));
            used[pin] = used[pin] || (i + 1);
        });

        if (motor.sleep === null) motor.sleep = -1;
        else {
            check(motor.sleep, T("motors.colSleep"));
            sleeps.push({ pin: motor.sleep, row: i + 1 });
        }

        list.push(motor);
    });

    // A sleep pin may be shared between motors, but not be one of their pins.
    sleeps.forEach(function (s) {
        if (used[s.pin] && !problem) problem = T("motors.row").replace("%n", s.row) + T("motors.sleepIsMotor").replace("%p", s.pin);
    });

    return { list: list, problem: problem };
}

function motorsAskStatus() {
    if (handler.ws && handler.ws.readyState === WebSocket.OPEN) handler.send(new Blob(["/rc/motors"]), "motors", true, false);
}

function motorsStopAll() {
    handler.send(new Blob(["/rc/motors/stop"]), "motors/stop", true, false);
}

// First line the settings, then "<n>\t<name>\t<role>\t<pins>\t<power>", then problems.
onMessage("/rc/motors", function (text) {
    var box = document.getElementById("motors_status");
    if (!box) return;
    box.textContent = text.split("\n").map(function (line) {
        var f = line.split("\t");
        return (f.length === 5) ? (f[0] + ". " + f[1] + " (" + f[2] + "): " + f[3] + " → " + f[4]) : line;
    }).join("\n").trim() || "—";
});

// Timed runs answer how they went; the test buttons send one every 250 ms.
onMessage("/rc/motor", function (text) {
    if (!/^motor \d+ at /.test(text)) hudToast("bad", "motor: " + text);
});

onConfigLoaded(function (config) {
    var body = document.getElementById("motors_rows");
    if (!body) return;
    while (body.firstChild) body.removeChild(body.firstChild);
    var list = (config.motors && Array.isArray(config.motors.list)) ? config.motors.list : [];
    list.forEach(function (motor) { motorsAddRow(motor); });
    motorsAskStatus();
});

onConfigSave(function (config) {
    if (!document.getElementById("motors_rows")) return;
    var rows = motorsRows();
    if (rows.problem) {
        hudToast("bad", rows.problem);
        if (typeof showSubTab === "function") showSubTab("sub_motors");
        return false;
    }
    config.motors = config.motors || {};
    config.motors.list = rows.list;
});

// The board takes the new settings as soon as they are written.
onConfigSent(function () { setTimeout(motorsAskStatus, 500); });
onSubTabShown("sub_motors", motorsAskStatus);
