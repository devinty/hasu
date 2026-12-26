import QtQuick
import QtQuick.Controls
import Hasu.Motion 1.0

Dialog {
    id: root
    anchors.centerIn: parent

    header: Text {
        width: root.width
        leftPadding: 20
        rightPadding: 20
        topPadding: 18
        bottomPadding: 8
        text: root.title
        color: Theme.ink
        font.pixelSize: 18
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
    }

    background: Rectangle {
        color: Theme.surfaceHigh
        radius: Theme.corner + 8
        border.width: 1
        border.color: Theme.outline
    }
}