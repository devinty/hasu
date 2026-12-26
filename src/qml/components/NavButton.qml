import QtQuick
import QtQuick.Controls
import Hasu.Motion 1.0
import "../Design.js" as Design

Item {
    id: root
    property string label: ""
    property bool active: false
    signal activated()

    implicitWidth: 104
    implicitHeight: 52
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: root.activated()

    HoverHandler { id: hover }

    Rectangle {
        anchors.fill: parent
        radius: 26
        color: hover.hovered && !root.active ? Design.hover(Theme.dark) : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 160 } }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: 24
        color: "transparent"
        border.width: root.activeFocus ? 2 : 0
        border.color: Design.accentBlue(Theme.dark)
    }

    Text {
        anchors.centerIn: parent
        text: root.label
        color: root.active ? Design.accentBlue(Theme.dark) : Theme.ink
        opacity: root.active ? 1 : 0.72
        font.pixelSize: 14
        font.weight: Font.DemiBold
        font.letterSpacing: 0.2
    }

    TapHandler {
        onTapped: {
            root.forceActiveFocus()
            root.activated()
        }
    }
    Keys.onReturnPressed: root.activated()
    Keys.onSpacePressed: root.activated()
}
