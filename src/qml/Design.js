.pragma library

// Desktop presentation tokens layered on top of Motion's Theme singleton.
// Motion owns the base palette, spacing unit and spring. These helpers add the
// blue/violet companion accents and semantic colours the application needs.

function accentBlue(dark) { return dark ? "#8fb0ff" : "#2f52c8" }
function accentBlueSoft(dark) { return dark ? "#22304f" : "#dde6ff" }
function accentViolet(dark) { return dark ? "#c0a4ff" : "#6b46c1" }
function accentVioletSoft(dark) { return dark ? "#2f2747" : "#ece4ff" }
function positive(dark) { return dark ? "#5fd6a3" : "#157a53" }
function negative(dark) { return dark ? "#ff8fa3" : "#b3243f" }
function warning(dark) { return dark ? "#f2c15f" : "#8a5a00" }
function muted(dark) { return dark ? "#bdb2cf" : "#5d5470" }
function faint(dark) { return dark ? "#8a809c" : "#8b8299" }
function hairline(dark) { return dark ? "#26ffffff" : "#16000000" }
function glass(dark) { return dark ? "#0dffffff" : "#b8ffffff" }
function glassStrong(dark) { return dark ? "#14ffffff" : "#e6ffffff" }
function hover(dark) { return dark ? "#14ffffff" : "#0d000000" }
function selected(dark) { return dark ? "#1f4a7dff" : "#e0e9ff" }
function scrim(dark) { return dark ? "#99000000" : "#66000000" }

function stateColour(state, dark) {
    if (state === "correct") return positive(dark)
    if (state === "wrong") return negative(dark)
    if (state === "pending") return warning(dark)
    return muted(dark)
}

function stateLabel(state) {
    if (state === "correct") return "Correct"
    if (state === "wrong") return "Wrong"
    if (state === "pending") return "Pending"
    if (state === "blank") return "Blank"
    return ""
}

function percent(value) {
    return Math.round(Math.max(0, Math.min(1, value)) * 100) + "%"
}

function elapsed(ms) {
    var total = Math.max(0, Math.floor(ms / 1000))
    var minutes = Math.floor(total / 60)
    var seconds = total % 60
    return (minutes < 10 ? "0" : "") + minutes + ":" + (seconds < 10 ? "0" : "") + seconds
}
