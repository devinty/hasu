import QtQuick
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design

Item {
    id: root
    property string message: ""
    property bool shown: false

    implicitWidth: Math.min(620, label.implicitWidth + 44)
    implicitHeight: 48
    width: implicitWidth
    height: implicitHeight
    opacity: shown ? 1 : 0
    y: shown ? 0 : 10

    Behavior on opacity {
        NumberAnimation { duration: Theme.reducedMotion ? 0 : 200; easing.type: Easing.OutCubic }
    }
    Behavior on y {
        enabled: !Theme.reducedMotion
        Spring {}
    }

    function show(text) {
        message = text
        shown = true
        hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: 3600
        onTriggered: root.shown = false
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.dark ? "#f226213f" : "#faffffff"
        border.width: 1
        border.color: Design.hairline(Theme.dark)
    }

    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(560, implicitWidth)
        text: root.message
        color: Theme.ink
        font.pixelSize: 13
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }
}
