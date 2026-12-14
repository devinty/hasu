import QtQuick
import Hasu.Motion 1.0
import "../Design.js" as Design

// Ambient canvas shared by every screen. Drift is a slow, interruptible
// binding change animated through a Behavior so reduced motion simply stops it.
Item {
    id: root
    clip: true

    Rectangle {
        anchors.fill: parent
        color: Theme.canvas
    }

    Rectangle {
        id: blueDrift
        property bool far: false
        width: 920
        height: 920
        radius: 460
        x: far ? -120 : -280
        y: -340
        color: Design.accentBlue(Theme.dark)
        opacity: Theme.dark ? 0.14 : 0.10
        Behavior on x {
            enabled: !Theme.reducedMotion
            NumberAnimation { duration: 19000; easing.type: Easing.InOutSine }
        }
        Timer {
            interval: 19000
            running: !Theme.reducedMotion
            repeat: true
            onTriggered: blueDrift.far = !blueDrift.far
        }
    }

    Rectangle {
        id: violetDrift
        property bool far: false
        width: 760
        height: 760
        radius: 380
        x: far ? parent.width - 620 : parent.width - 780
        y: parent.height - 480
        color: Design.accentViolet(Theme.dark)
        opacity: Theme.dark ? 0.12 : 0.08
        Behavior on x {
            enabled: !Theme.reducedMotion
            NumberAnimation { duration: 23000; easing.type: Easing.InOutSine }
        }
        Timer {
            interval: 23000
            running: !Theme.reducedMotion
            repeat: true
            onTriggered: violetDrift.far = !violetDrift.far
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#00000000" }
            GradientStop { position: 1.0; color: Theme.dark ? "#66000000" : "#12000000" }
        }
    }
}
