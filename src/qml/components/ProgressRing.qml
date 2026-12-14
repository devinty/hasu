import QtQuick
import Hasu.Motion 1.0
import "../Design.js" as Design

Item {
    id: root
    property real value: 0
    property color tint: Theme.accent
    property color trackColor: Design.hairline(Theme.dark)
    property int thickness: 10
    property string title: ""
    property string caption: ""

    implicitWidth: 164
    implicitHeight: 164

    Canvas {
        id: canvas
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var c = width / 2
            var r = Math.min(width, height) / 2 - root.thickness / 2 - 1
            ctx.lineWidth = root.thickness
            ctx.lineCap = "round"
            ctx.beginPath()
            ctx.arc(c, c, r, 0, Math.PI * 2)
            ctx.strokeStyle = root.trackColor
            ctx.stroke()
            var sweep = Math.max(0, Math.min(1, root.value))
            if (sweep > 0.001) {
                ctx.beginPath()
                ctx.arc(c, c, r, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * sweep)
                ctx.strokeStyle = root.tint
                ctx.stroke()
            }
        }
        Connections {
            target: root
            function onValueChanged() { canvas.requestPaint() }
            function onTintChanged() { canvas.requestPaint() }
            function onTrackColorChanged() { canvas.requestPaint() }
        }
    }

    Behavior on value {
        enabled: !Theme.reducedMotion
        Spring {}
    }

    Column {
        anchors.centerIn: parent
        spacing: 2
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.title
            color: Theme.ink
            font.pixelSize: 30
            font.weight: Font.Bold
            textFormat: Text.PlainText
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.caption
            color: Design.muted(Theme.dark)
            font.pixelSize: 12
            textFormat: Text.PlainText
        }
    }
}
