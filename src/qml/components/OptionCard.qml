import QtQuick
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design

// A selectable answer card. It is application-specific composition rather than
// a competing control: focus, keyboard and accessibility follow Qt conventions.
Item {
    id: root
    property int optionIndex: 0
    property string text: ""
    property bool selected: false
    property bool multiple: false
    signal toggled()

    implicitHeight: Math.max(58, label.implicitHeight + 30)
    activeFocusOnTab: true
    Accessible.role: multiple ? Accessible.CheckBox : Accessible.RadioButton
    Accessible.name: text
    Accessible.checkable: true
    Accessible.checked: selected
    Accessible.onPressAction: root.toggled()

    HoverHandler { id: hover }
    TapHandler {
        onTapped: {
            root.forceActiveFocus()
            root.toggled()
        }
    }
    Keys.onSpacePressed: root.toggled()
    Keys.onReturnPressed: root.toggled()

    Rectangle {
        anchors.fill: parent
        radius: 18
        color: root.selected ? Design.selected(Theme.dark)
                             : hover.hovered ? Design.glassStrong(Theme.dark)
                                             : Design.glass(Theme.dark)
        border.width: root.activeFocus ? 2 : 1
        border.color: root.selected || root.activeFocus ? Design.accentBlue(Theme.dark)
                                                       : Design.hairline(Theme.dark)
        Behavior on color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 150 } }
        Behavior on border.color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 150 } }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 16
        spacing: 14

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 30
            height: 30
            radius: 15
            color: root.selected ? Design.accentBlue(Theme.dark) : Design.hairline(Theme.dark)
            Text {
                anchors.centerIn: parent
                text: root.optionIndex + 1
                color: root.selected ? (Theme.dark ? "#101828" : "#ffffff") : Theme.ink
                font.pixelSize: 13
                font.weight: Font.Bold
            }
        }

        Text {
            id: label
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            text: root.text
            color: Theme.ink
            font.pixelSize: 15
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
        }

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            width: 18
            height: 18
            radius: root.multiple ? 5 : 9
            color: root.selected ? Design.accentBlue(Theme.dark) : "transparent"
            border.width: 1.5
            border.color: root.selected ? Design.accentBlue(Theme.dark)
                                       : Design.faint(Theme.dark)
            Text {
                anchors.centerIn: parent
                visible: root.selected
                text: "✓"
                color: Theme.dark ? "#101828" : "#ffffff"
                font.pixelSize: 11
                font.weight: Font.Bold
            }
        }
    }
}
