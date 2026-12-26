import QtQuick
import QtQuick.Controls
import Hasu.Motion 1.0
import "../Design.js" as Design

Rectangle {
    id: root
    property string text: ""
    property color tint: Design.accentBlue(Theme.dark)
    property color fill: "transparent"
    property bool interactive: false
    signal tapped()

    implicitWidth: label.implicitWidth + 22
    implicitHeight: 28
    radius: 14
    color: fill
    border.width: 1
    border.color: tint

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.tint
        font.pixelSize: 12
        font.weight: Font.DemiBold
        font.letterSpacing: 0.3
        textFormat: Text.PlainText
    }

    HoverHandler { enabled: root.interactive; id: hover }
    TapHandler {
        enabled: root.interactive
        onTapped: root.tapped()
    }
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: "transparent"
        border.width: root.activeFocus ? 2 : 0
        border.color: Design.accentBlue(Theme.dark)
        visible: root.interactive
    }
    activeFocusOnTab: root.interactive
    Accessible.role: Accessible.Button
    Accessible.name: root.text
    Accessible.onPressAction: root.tapped()
    Keys.onReturnPressed: if (root.interactive) root.tapped()
    Keys.onSpacePressed: if (root.interactive) root.tapped()
}
