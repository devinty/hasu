import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design

// Floating bottom navigation island. The shared indicator springs between
// entries, so selection reads as one connected object rather than five toggles.
Item {
    id: root
    objectName: "navigationIsland"
    property string current: ""
    signal navigate(string name)

    readonly property var entries: [
        { key: "dashboard", label: "Home" },
        { key: "bank", label: "Bank" },
        { key: "sets", label: "Sets" },
        { key: "progress", label: "Progress" },
        { key: "settings", label: "Settings" }
    ]
    readonly property int activeIndex: {
        for (var i = 0; i < entries.length; i++) {
            if (entries[i].key === current)
                return i
        }
        return -1
    }

    implicitWidth: 16 + entries.length * 104 + (entries.length - 1) * 2
    implicitHeight: 68
    width: implicitWidth
    height: implicitHeight

    Rectangle {
        anchors.fill: panel
        anchors.margins: -14
        radius: height / 2
        color: Design.accentBlue(Theme.dark)
        opacity: Theme.dark ? 0.12 : 0.08
    }

    Surface {
        id: panel
        anchors.fill: parent
        padding: 0

        Rectangle {
            id: indicator
            x: 8 + Math.max(0, root.activeIndex) * 106
            y: 8
            width: 104
            height: 52
            radius: 26
            color: Design.accentBlueSoft(Theme.dark)
            visible: root.activeIndex >= 0
            Behavior on x {
                enabled: !Theme.reducedMotion
                Spring {}
            }
            Behavior on color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 180 } }
        }

        Row {
            x: 8
            y: 8
            spacing: 2
            Repeater {
                model: root.entries
                delegate: NavButton {
                    required property var modelData
                    required property int index
                    objectName: "nav-" + modelData.key
                    label: modelData.label
                    active: root.current === modelData.key
                    onActivated: root.navigate(modelData.key)
                }
            }
        }
    }
}
