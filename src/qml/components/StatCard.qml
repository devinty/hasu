import QtQuick
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design

Surface {
    id: root
    property string label: ""
    property string value: ""
    property string caption: ""
    property color tint: Design.accentBlue(Theme.dark)

    implicitHeight: 138
    Layout.fillWidth: true

    ColumnLayout {
        anchors.fill: parent
        spacing: 2

        Text {
            Layout.fillWidth: true
            text: root.label.toUpperCase()
            color: Design.muted(Theme.dark)
            font.pixelSize: 11
            font.weight: Font.DemiBold
            font.letterSpacing: 1.2
            textFormat: Text.PlainText
        }
        Text {
            Layout.fillWidth: true
            text: root.value
            color: root.tint
            font.pixelSize: 34
            font.weight: Font.Bold
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
        Text {
            Layout.fillWidth: true
            Layout.maximumHeight: 34
            text: root.caption
            color: Theme.ink
            opacity: 0.72
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
    }
}
