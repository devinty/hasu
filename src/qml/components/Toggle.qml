import QtQuick
import Hasu.Motion 1.0
import "../Design.js" as Design

// Desktop toggle. A pill with a spring-driven knob, styled from Motion tokens.
// It mirrors the subset of the Qt Quick Controls Switch API used by the screens
// so keyboard and accessibility behaviour stays explicit and consistent.
Item {
    id: root
    property bool checked: false
    property string accessibleName: ""

    signal toggled()

    implicitWidth: 52
    implicitHeight: 30
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.45

    Accessible.role: Accessible.CheckBox
    Accessible.name: accessibleName
    Accessible.checked: checked
    Accessible.onPressAction: toggle()

    function toggle() {
        if (!enabled)
            return
        checked = !checked
        toggled()
    }

    Keys.onSpacePressed: toggle()
    Keys.onReturnPressed: toggle()
    Keys.onEnterPressed: toggle()

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? Design.accentViolet(Theme.dark)
                            : Design.glassStrong(Theme.dark)
        border.width: 1
        border.color: root.activeFocus ? Design.accentBlue(Theme.dark)
                                       : (root.checked ? Design.accentViolet(Theme.dark)
                                                       : Design.hairline(Theme.dark))
        Behavior on color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 160 } }

        Rectangle {
            width: 24
            height: 24
            radius: 12
            y: 3
            x: root.checked ? parent.width - width - 3 : 3
            color: root.checked ? Theme.onAccent : Theme.ink
            Behavior on x {
                enabled: !Theme.reducedMotion
                Spring {}
            }
        }
    }

    TapHandler { onTapped: root.toggle() }
}
