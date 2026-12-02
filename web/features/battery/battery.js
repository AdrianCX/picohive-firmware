
var BATTERY_EVERY_MS = (parseInt("{{every}}", 10) || 10) * 1000;
var battery = { asked: 0, at: 0, volts: null, percent: null, state: "", cal: 1, off: false };

function batteryBadges() { return document.querySelectorAll(".battery-badge"); }

function batteryFillBadge(badge) {
    if (!badge.firstChild) {
        badge.innerHTML = '<span class="battery-cell"><i class="battery-fill"></i></span><span class="battery-text"></span>';
    }
}

function batteryPaint() {
    var stale = !battery.at || (Date.now() - battery.at > BATTERY_EVERY_MS * 3 + 5000);
    batteryBadges().forEach(function (badge) {
        batteryFillBadge(badge);
        var show = !battery.off && battery.volts !== null;
        badge.classList.toggle("battery-on", show);
        if (!show) return;
        badge.classList.toggle("battery-low", battery.state === "low");
        badge.classList.toggle("battery-critical", battery.state === "critical");
        badge.classList.toggle("battery-stale", stale);
        var pct = Math.max(0, Math.min(100, battery.percent || 0));
        badge.querySelector(".battery-fill").style.width = "calc(" + pct + "% - 2px)";
        badge.querySelector(".battery-text").textContent = battery.volts.toFixed(2) + " V · " + pct + "%";
        badge.title = T("battery.title") + ": " + battery.volts.toFixed(2) + " V, " + pct + "% (" + battery.state + ")";
    });
}

function batteryAsk() {
    if (!handler.ws || handler.ws.readyState !== WebSocket.OPEN) return;
    battery.asked = Date.now();
    handler.send(new Blob(["/rc/battery"]), "battery", true, false);
}

onMessage("/rc/battery", function (text) {
    var now = document.getElementById("battery_now");
    if (now) now.textContent = text;

    var m = /^([\d.]+) V (\d+)% (\w+)/.exec(text);
    battery.off = /^battery off/.test(text);
    if (m) {
        battery.volts = parseFloat(m[1]);
        battery.percent = parseInt(m[2], 10);
        battery.state = m[3];
        battery.at = Date.now();
        var cal = /cal ([\d.]+)/.exec(text);
        if (cal) battery.cal = parseFloat(cal[1]);
    }
    batteryPaint();
});

function batteryCalibrate() {
    var measured = parseFloat(document.getElementById("battery_measured").value);
    if (!(measured > 0) || !battery.volts) {
        hudToast("bad", T("battery.calNeed"));
        return;
    }
    var cal = battery.cal * measured / battery.volts;
    if (cal < 0.5 || cal > 1.5) {
        hudToast("bad", T("battery.calRange").replace("%c", cal.toFixed(4)));
        return;
    }
    document.getElementById("battery_cal").value = cal.toFixed(4);
    hudToast("ok", T("battery.calDone").replace("%c", cal.toFixed(4)));
}

document.addEventListener("DOMContentLoaded", function () {
    var head = document.querySelector(".masthead");
    if (head && !head.querySelector(".battery-badge")) {
        var badge = document.createElement("span");
        badge.className = "battery-badge";
        head.appendChild(badge);
    }

    setInterval(function () {
        if (!document.hidden && (Date.now() - battery.asked >= BATTERY_EVERY_MS)) batteryAsk();
        batteryPaint();
    }, 1000);
});

onConfigSent(function () { setTimeout(batteryAsk, 600); });
onSubTabShown("sub_battery", batteryAsk);
