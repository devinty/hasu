import QtQuick
import QtQuick.Controls
import Hasu.Motion 1.0
import "../Design.js" as Design

TextArea {
    id: control
    property string label: ""

    implicitHeight: 160
    color: Theme.ink
    placeholderTextColor: Design.faint(Theme.dark)
    selectionColor: Design.accentBlue(Theme.dark)
    selectedTextColor: Theme.dark ? "#101828" : "#ffffff"
    font.pixelSize: 15
    leftPadding: 16
    rightPadding: 16
    topPadding: 12
    bottomPadding: 12
    wrapMode: TextEdit.Wrap
    textFormat: TextEdit.PlainText
    selectByMouse: true

    background: Rectangle {
        radius: 16
        color: Design.glass(Theme.dark)
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Design.accentBlue(Theme.dark)
                                          : Design.hairline(Theme.dark)
        Behavior on border.color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 150 } }
    }

    Accessible.name: label.length > 0 ? label : placeholderText
}